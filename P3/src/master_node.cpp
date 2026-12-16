#include "master_node.h"
#include "optimizer.h"
#include "settings.h"
#include "protocol.h"
#include "radio.h"
#include "duty_cycle.h"

enum MasterState {
  WAITING_TO_SEND,  // Esperando a que el duty cycle permita el siguiente envío
  TRANSMITTING,
  WAITING_REPLY
};

static MasterState state = WAITING_TO_SEND;

// Tipo de cambio de configuración propuesto
enum ConfigMove {
  MOVE_FORWARD,    // Más rápida o con menos potencia: se guarda la actual para poder volver
  MOVE_STEP_BACK,  // Vuelta a la última que funcionó (ya sacada del historial)
  MOVE_REINFORCE   // Más robusta que la actual, que se descarta
};

static LoRaConfig_t currentConfig;
static LoRaConfig_t previousConfig;  // La de antes del último cambio, por si la nueva no funciona
static ConfigMove   lastMove = MOVE_STEP_BACK;  // Cómo se llegó a currentConfig
static bool answeredInCurrent = false;  // El esclavo ya ha respondido con la configuración actual

static uint8_t      nextType = MSG_PROBE;  // Próximo mensaje a enviar: PROBE o CONFIG_REQ
static LoRaConfig_t requestedConfig;       // Configuración propuesta en el CONFIG_REQ
static ConfigMove   requestMove = MOVE_FORWARD;
static bool         convergedNotified = false;

static uint8_t  msgCount   = 0;
static uint8_t  lastSentId = 0;
static uint8_t  failures   = 0;  // Mensajes seguidos sin respuesta
static uint8_t  goodProbes = 0;  // Sondeos buenos seguidos con la configuración actual

static uint32_t nextTxMs        = 0;
static uint32_t replyDeadlineMs = 0;
static uint32_t lastTxBeginMs   = 0;

// Calidad del último paquete recibido del esclavo, que se le informa en el sondeo
static float lastRssi = 0;
static float lastSnr  = 0;

static bool timeReached(uint32_t instantMs) {
  return (int32_t)(millis() - instantMs) >= 0;
}

static void switchTo(const LoRaConfig_t &config) {
  currentConfig = config;
  radioApplyConfig(currentConfig);
  answeredInCurrent = false;
  goodProbes = 0;
  Serial.print("==> Radio now using [");
  printConfig(currentConfig);
  Serial.print("], ToA ");
  Serial.print(timeOnAirMs(currentConfig, PACKET_LENGTH), 1);
  Serial.println(" ms");
}

static void requestConfig(const LoRaConfig_t &config, ConfigMove move, const char *reason) {
  requestedConfig   = config;
  requestMove       = move;
  convergedNotified = false;
  nextType = MSG_CONFIG_REQ;
  Serial.print(reason);
  Serial.print(": [");
  printConfig(config);
  Serial.print("], ToA ");
  Serial.print(timeOnAirMs(config, PACKET_LENGTH), 1);
  Serial.println(" ms");
}

// La calidad no llega a los umbrales. Si se llegó aquí acelerando, se
// vuelve a la última configuración que funcionó; si no queda ninguna, se
// pide una más robusta que la actual
static void requestStepBack() {
  optimizerReject(currentConfig);

  if (optimizerHasHistory()) {
    requestConfig(optimizerPopPrevious(), MOVE_STEP_BACK, "Going back to the previous configuration");
    return;
  }

  LoRaConfig_t candidate;
  if (optimizerReinforce(currentConfig, candidate)) {
    const char *reason = (candidate.txPower > currentConfig.txPower)
                             ? "No previous configuration: raising the TX power"
                             : "No previous configuration and TX power at its limit: more robust modulation";
    requestConfig(candidate, MOVE_REINFORCE, reason);
  } else {
    Serial.println("No more robust configuration available: staying in the current one");
    nextType = MSG_PROBE;
  }
}

static void sendNext() {
  Message_t message;
  message.type         = nextType;
  message.config       = (nextType == MSG_CONFIG_REQ) ? requestedConfig : currentConfig;
  message.reportedRssi = lastRssi;
  message.reportedSnr  = lastSnr;
  message.msgId        = msgCount++;

  uint8_t packet[PACKET_LENGTH];
  buildPacket(message, packet);

  lastSentId = message.msgId;
  radioSend(packet, PACKET_LENGTH);
  state = TRANSMITTING;

  printMessage("\nSending", message, false);
  Serial.print("Packet: ");
  printBinaryPayload(packet, PACKET_LENGTH);
  Serial.println();
}

static void onTxFinished(uint32_t txTimeMs) {
  uint32_t beginMs = radioLastTxBeginMs();
  float toaMs = timeOnAirMs(currentConfig, PACKET_LENGTH);
  printTxReport(txTimeMs, toaMs, beginMs - lastTxBeginMs);
  lastTxBeginMs = beginMs;

  // Se respeta el duty cycle tanto con el tiempo teórico como con el medido
  uint32_t interval = expectedTxIntervalMs(currentConfig);
  uint32_t measuredInterval = dutyCycleIntervalMs(txTimeMs);
  if (measuredInterval > interval) interval = measuredInterval;
  nextTxMs = beginMs + interval;

  // La respuesta del esclavo dura lo mismo que nuestro mensaje
  replyDeadlineMs = beginMs + (uint32_t)(2 * toaMs) + REPLY_MARGIN_MS;
  state = WAITING_REPLY;
}

static void handleReport(const Message_t &reply) {
  LinkQuality_t quality = {(float)reply.rssi, reply.snr, reply.reportedRssi, reply.reportedSnr};
  printLinkQuality(quality);

  if (!linkQualityOk(quality)) {
    Serial.println("Link quality below thresholds");
    requestStepBack();
    return;
  }

  // Una configuración solo se da por buena tras varios sondeos seguidos
  // por encima de los umbrales, para no avanzar por una medida puntual
  if (goodProbes < VALIDATION_PROBES) goodProbes++;
  if (goodProbes < VALIDATION_PROBES) {
    nextType = MSG_PROBE;
    Serial.print("Link OK (");
    Serial.print(goodProbes);
    Serial.print("/");
    Serial.print(VALIDATION_PROBES);
    Serial.println(" probes): validating the configuration");
    return;
  }

  // Primero se acorta el tiempo en el aire; cuando ya no se puede, se
  // ahorra potencia mientras el enlace vaya sobrado
  LoRaConfig_t candidate;
  if (optimizerNextCandidate(currentConfig, candidate)) {
    requestConfig(candidate, MOVE_FORWARD, "Link OK. Next candidate");
  } else if (optimizerLowerPower(currentConfig, quality, candidate)) {
    requestConfig(candidate, MOVE_FORWARD, "Link OK with spare margin. Lowering the TX power");
  } else {
    nextType = MSG_PROBE;
    if (!convergedNotified) {
      Serial.print("Link OK. Optimal configuration reached: [");
      printConfig(currentConfig);
      Serial.print("], ToA ");
      Serial.print(timeOnAirMs(currentConfig, PACKET_LENGTH), 1);
      Serial.println(" ms. Monitoring the link");
      convergedNotified = true;
    }
  }
}

static void handleAck() {
  // Al avanzar se guarda la configuración que funcionaba para poder volver
  if (requestMove == MOVE_FORWARD) optimizerPushHistory(currentConfig);
  previousConfig = currentConfig;
  lastMove = requestMove;
  switchTo(requestedConfig);
  nextType = MSG_PROBE;  // Lo primero es comprobar la nueva configuración
}

static void handleNack() {
  Serial.println("Slave rejected the configuration");
  optimizerReject(requestedConfig);
  nextType = MSG_PROBE;
}

static void handlePacket(const RawPacket_t &packet) {
  Message_t reply;
  if (!parseMessage(packet, reply)) return;

  // El tipo indica el sentido: el maestro solo atiende respuestas del esclavo
  if (sentByMaster(reply.type)) {
    Serial.println("Receiving error: this message is not for me");
    return;
  }

  lastRssi = reply.rssi;
  lastSnr  = reply.snr;
  printMessage("Received", reply, true);

  if (state != WAITING_REPLY || reply.msgId != lastSentId) {
    Serial.println("Late or unexpected reply: discarded");
    return;
  }

  state = WAITING_TO_SEND;
  failures = 0;
  answeredInCurrent = true;

  if (nextType == MSG_PROBE && reply.type == MSG_REPORT) {
    handleReport(reply);
  } else if (nextType == MSG_CONFIG_REQ && reply.type == MSG_CONFIG_ACK &&
             configEquals(reply.config, requestedConfig)) {
    handleAck();
  } else if (nextType == MSG_CONFIG_REQ && reply.type == MSG_CONFIG_NACK) {
    handleNack();
  } else {
    Serial.println("Reply does not match the request: it will be sent again");
  }
}

static void handleTimeout() {
  state = WAITING_TO_SEND;
  failures++;
  Serial.print("No reply to #");
  Serial.print(lastSentId);
  Serial.print(" (consecutive failures: ");
  Serial.print(failures);
  Serial.println(")");

  // En la configuración segura se insiste indefinidamente
  if (configEquals(currentConfig, SAFE_CONFIG)) return;

  if (!answeredInCurrent && nextType == MSG_PROBE && failures >= MAX_ATTEMPTS) {
    // El esclavo nunca respondió con la nueva configuración. Él también
    // volverá a la anterior al no recibir nada (ver slave_node.cpp)
    Serial.println("Slave unreachable with the new configuration: reverting");
    optimizerReject(currentConfig);
    // Si se había guardado en el historial, se saca: se vuelve a ella
    if (lastMove == MOVE_FORWARD) optimizerPopPrevious();
    lastMove = MOVE_STEP_BACK;
    switchTo(previousConfig);
    answeredInCurrent = true;  // Es una configuración que ya funcionó
    failures = 0;
    convergedNotified = false;
  } else if (failures >= LINK_LOST_ATTEMPTS) {
    Serial.println("Link lost: falling back to the safe configuration");
    optimizerReset();
    previousConfig = SAFE_CONFIG;
    lastMove = MOVE_STEP_BACK;
    switchTo(SAFE_CONFIG);
    failures = 0;
    nextType = MSG_PROBE;
    convergedNotified = false;
  }
}

void masterBegin() {
  Serial.println("LoRa link optimizer - MASTER node");

  currentConfig  = SAFE_CONFIG;
  previousConfig = SAFE_CONFIG;
  if (!radioBegin(currentConfig)) {
    while (true);
  }
  optimizerReset();

  Serial.print("Starting with [");
  printConfig(currentConfig);
  Serial.print("], ToA ");
  Serial.print(timeOnAirMs(currentConfig, PACKET_LENGTH), 1);
  Serial.println(" ms\n");

  nextTxMs = millis() + 1000;
  lastTxBeginMs = millis();
}

void masterUpdate() {
  uint32_t txTimeMs;
  if (radioPollTxDone(txTimeMs)) onTxFinished(txTimeMs);

  RawPacket_t packet;
  if (radioReceive(packet)) handlePacket(packet);

  if (state == WAITING_REPLY && timeReached(replyDeadlineMs)) handleTimeout();

  if (state == WAITING_TO_SEND && timeReached(nextTxMs)) sendNext();
}
