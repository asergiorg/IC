#include "slave_node.h"
#include "settings.h"
#include "protocol.h"
#include "radio.h"
#include "duty_cycle.h"

static LoRaConfig_t currentConfig;
static LoRaConfig_t previousConfig;  // Para volver atrás si la nueva no funciona

// Tras confirmar un CONFIG_REQ hay que esperar a que acabe de enviarse el
// ACK antes de cambiar la radio
static bool         applyAfterTx = false;
static LoRaConfig_t configToApply;

// Configuración recién aplicada de la que aún no se ha oído al maestro
static bool     pendingConfirmation = false;
static uint32_t pendingSinceMs = 0;

static uint32_t lastRxMs      = 0;  // Último mensaje válido del maestro
static uint32_t lastTxBeginMs = 0;

static void switchTo(const LoRaConfig_t &config) {
  currentConfig = config;
  radioApplyConfig(currentConfig);
  Serial.print("==> Radio now using [");
  printConfig(currentConfig);
  Serial.print("], ToA ");
  Serial.print(timeOnAirMs(currentConfig, PACKET_LENGTH), 1);
  Serial.println(" ms");
}

// Tiempo que el maestro puede tardar en dar por fallida una configuración
// nueva: primer sondeo (separado según la configuración anterior) más sus
// reintentos. Se añade un 25 % de margen
static uint32_t pendingTimeoutMs() {
  uint32_t ms = expectedTxIntervalMs(previousConfig) +
                (MAX_ATTEMPTS + 1) * expectedTxIntervalMs(currentConfig);
  return ms + ms / 4 + REPLY_MARGIN_MS;
}

// Tiempo sin oír al maestro para dar el enlace por perdido
static uint32_t linkLostTimeoutMs() {
  uint32_t ms = (LINK_LOST_ATTEMPTS + 2) * expectedTxIntervalMs(currentConfig);
  return ms + ms / 4;
}

static void sendReply(const Message_t &reply) {
  uint8_t payload[PAYLOAD_LENGTH];
  buildPayload(reply, payload);
  radioSend(MASTER_ADDRESS, reply.msgId, payload, PAYLOAD_LENGTH);

  printMessage("Sending", reply, false);
  Serial.print("Payload: ");
  printBinaryPayload(payload, PAYLOAD_LENGTH);
  Serial.println();
}

static void handlePacket(const RawPacket_t &packet) {
  if (!packetIsFrom(packet, SLAVE_ADDRESS, MASTER_ADDRESS)) {
    Serial.println("Receiving error: this message is not for me");
    return;
  }

  Message_t request;
  if (!parseMessage(packet, request)) return;

  Serial.println();
  printMessage("Received", request, true);

  // No se puede responder mientras sigue en curso la respuesta anterior
  if (radioIsTransmitting() || applyAfterTx) {
    Serial.println("Busy transmitting: message ignored");
    return;
  }

  lastRxMs = millis();
  if (pendingConfirmation) {
    pendingConfirmation = false;
    Serial.println("Master reached with the new configuration");
  }

  // La respuesta lleva el mismo Id y la calidad con que se recibió la petición
  Message_t reply;
  reply.msgId        = request.msgId;
  reply.config       = currentConfig;
  reply.reportedRssi = request.rssi;
  reply.reportedSnr  = request.snr;

  switch (request.type) {
    case MSG_PROBE:
      reply.type = MSG_REPORT;
      break;

    case MSG_CONFIG_REQ:
      reply.config = request.config;
      if (configIsValid(request.config)) {
        reply.type    = MSG_CONFIG_ACK;
        configToApply = request.config;
        applyAfterTx  = true;
      } else {
        reply.type = MSG_CONFIG_NACK;
      }
      break;

    default:
      Serial.println("Unexpected message type for the slave: ignored");
      return;
  }

  sendReply(reply);
}

static void onTxFinished(uint32_t txTimeMs) {
  uint32_t beginMs = radioLastTxBeginMs();
  printTxReport(txTimeMs, timeOnAirMs(currentConfig, PACKET_LENGTH), beginMs - lastTxBeginMs);
  lastTxBeginMs = beginMs;

  if (applyAfterTx) {
    applyAfterTx = false;
    previousConfig = currentConfig;
    switchTo(configToApply);
    pendingConfirmation = true;
    pendingSinceMs = millis();
  }
}

static void checkTimeouts() {
  uint32_t now = millis();

  if (pendingConfirmation) {
    if (now - pendingSinceMs > pendingTimeoutMs()) {
      Serial.println("\nNo news from the master with the new configuration: reverting");
      pendingConfirmation = false;
      switchTo(previousConfig);
      lastRxMs = now;
    }
    return;
  }

  if (!configEquals(currentConfig, SAFE_CONFIG) && now - lastRxMs > linkLostTimeoutMs()) {
    Serial.println("\nLink lost: falling back to the safe configuration");
    switchTo(SAFE_CONFIG);
    lastRxMs = now;
  }
}

void slaveBegin() {
  Serial.println("LoRa link optimizer - SLAVE node");

  currentConfig  = SAFE_CONFIG;
  previousConfig = SAFE_CONFIG;
  if (!radioBegin(SLAVE_ADDRESS, currentConfig)) {
    while (true);
  }

  Serial.print("Starting with [");
  printConfig(currentConfig);
  Serial.println("]. Waiting for the master...\n");

  lastRxMs = millis();
  lastTxBeginMs = millis();
}

void slaveUpdate() {
  uint32_t txTimeMs;
  if (radioPollTxDone(txTimeMs)) onTxFinished(txTimeMs);

  RawPacket_t packet;
  if (radioReceive(packet)) handlePacket(packet);

  if (!radioIsTransmitting() && !applyAfterTx) checkTimeouts();
}
