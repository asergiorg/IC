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

static LoRaConfig_t currentConfig;
static bool answeredInCurrent = false;  // El esclavo ya ha respondido con la configuración actual

static uint8_t      nextType = MSG_PROBE;  // Próximo mensaje a enviar: PROBE o CONFIG_REQ
static LoRaConfig_t requestedConfig;       // Configuración propuesta en el CONFIG_REQ
static bool         requestIsStepBack = false;
static bool         convergedNotified = false;

static uint16_t msgCount   = 0;
static uint16_t lastSentId = 0;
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

// Propone volver a la última configuración que funcionó
static void requestStepBack() {
  if (configEquals(currentConfig, SAFE_CONFIG)) {
    Serial.println("Already in the safe configuration: there is nothing slower to go back to");
    nextType = MSG_PROBE;
    return;
  }
  optimizerReject(currentConfig);
  requestedConfig   = optimizerPopPrevious();
  requestIsStepBack = true;
  convergedNotified = false;
  nextType = MSG_CONFIG_REQ;
}

static void sendNext() {
  Message_t message;
  message.type         = nextType;
  message.config       = (nextType == MSG_CONFIG_REQ) ? requestedConfig : currentConfig;
  message.reportedRssi = lastRssi;
  message.reportedSnr  = lastSnr;
  message.msgId        = msgCount++;

  uint8_t payload[PAYLOAD_LENGTH];
  buildPayload(message, payload);

  lastSentId = message.msgId;
  radioSend(SLAVE_ADDRESS, message.msgId, payload, PAYLOAD_LENGTH);
  state = TRANSMITTING;

  printMessage("\nSending", message, false);
  Serial.print("Payload: ");
  printBinaryPayload(payload, PAYLOAD_LENGTH);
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
    Serial.println("Link quality below thresholds: going back to the previous configuration");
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

  LoRaConfig_t candidate;
  if (optimizerNextCandidate(currentConfig, candidate)) {
    requestedConfig   = candidate;
    requestIsStepBack = false;
    convergedNotified = false;
    nextType = MSG_CONFIG_REQ;
    Serial.print("Link OK. Next candidate: [");
    printConfig(candidate);
    Serial.print("], ToA ");
    Serial.print(timeOnAirMs(candidate, PACKET_LENGTH), 1);
    Serial.println(" ms");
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
  if (!requestIsStepBack) optimizerPushHistory(currentConfig);
  switchTo(requestedConfig);
  nextType = MSG_PROBE;  // Lo primero es comprobar la nueva configuración
}

static void handleNack() {
  Serial.println("Slave rejected the configuration");
  optimizerReject(requestedConfig);
  nextType = MSG_PROBE;
}

static void handlePacket(const RawPacket_t &packet) {
  if (!packetIsFrom(packet, MASTER_ADDRESS, SLAVE_ADDRESS)) {
    Serial.println("Receiving error: this message is not for me");
    return;
  }

  Message_t reply;
  if (!parseMessage(packet, reply)) return;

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
    switchTo(optimizerPopPrevious());
    answeredInCurrent = true;  // Es una configuración que ya funcionó
    failures = 0;
    convergedNotified = false;
  } else if (failures >= LINK_LOST_ATTEMPTS) {
    Serial.println("Link lost: falling back to the safe configuration");
    optimizerReset();
    switchTo(SAFE_CONFIG);
    failures = 0;
    nextType = MSG_PROBE;
    convergedNotified = false;
  }
}

void masterBegin() {
  Serial.println("LoRa link optimizer - MASTER node");

  currentConfig = SAFE_CONFIG;
  if (!radioBegin(MASTER_ADDRESS, currentConfig)) {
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
