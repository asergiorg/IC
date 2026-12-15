#include "protocol.h"
#include "settings.h"
#include <math.h>

// RSSI en [-127.5, 0] dBm con resolución de 0.5 dB
static uint8_t encodeRssi(float rssi) {
  int value = (int)lroundf(-rssi * 2.0f);
  if (value < 0) value = 0;
  if (value > 255) value = 255;
  return (uint8_t)value;
}

static float decodeRssi(uint8_t value) {
  return -value / 2.0f;
}

// SNR en [-32, 31.75] dB con resolución de 0.25 dB, que es la del SX1276
static uint8_t encodeSnr(float snr) {
  int value = (int)lroundf(snr * 4.0f);
  if (value < -128) value = -128;
  if (value > 127) value = 127;
  return (uint8_t)(int8_t)value;
}

static float decodeSnr(uint8_t value) {
  return (int8_t)value / 4.0f;
}

void buildPayload(const Message_t &message, uint8_t payload[PAYLOAD_LENGTH]) {
  payload[0] = message.type;
  configPack(message.config, &payload[1]);
  payload[3] = encodeRssi(message.reportedRssi);
  payload[4] = encodeSnr(message.reportedSnr);
}

bool parseMessage(const RawPacket_t &packet, Message_t &message) {
  if (packet.declaredLength != packet.length) {
    Serial.print("Receiving error: declared message length ");
    Serial.print(packet.declaredLength);
    Serial.print(" does not match length ");
    Serial.println(packet.length);
    return false;
  }
  if (packet.length != PAYLOAD_LENGTH) {
    Serial.print("Receiving error: unexpected payload size ");
    Serial.println(packet.length);
    return false;
  }
  if (packet.payload[0] < MSG_PROBE || packet.payload[0] > MSG_CONFIG_NACK) {
    Serial.print("Receiving error: unknown message type 0x");
    Serial.println(packet.payload[0], HEX);
    return false;
  }

  message.type         = packet.payload[0];
  message.msgId        = packet.msgId;
  message.config       = configUnpack(&packet.payload[1]);
  message.reportedRssi = decodeRssi(packet.payload[3]);
  message.reportedSnr  = decodeSnr(packet.payload[4]);
  message.rssi         = packet.rssi;
  message.snr          = packet.snr;
  return true;
}

bool packetIsFrom(const RawPacket_t &packet, uint8_t localAddress, uint8_t expectedSender) {
  bool forMe = (packet.recipient == localAddress) || (packet.recipient == BROADCAST_ADDRESS);
  return forMe && packet.sender == expectedSender;
}

const char *messageTypeName(uint8_t type) {
  switch (type) {
    case MSG_PROBE:       return "PROBE";
    case MSG_REPORT:      return "REPORT";
    case MSG_CONFIG_REQ:  return "CONFIG_REQ";
    case MSG_CONFIG_ACK:  return "CONFIG_ACK";
    case MSG_CONFIG_NACK: return "CONFIG_NACK";
    default:              return "UNKNOWN";
  }
}

void printMessage(const char *prefix, const Message_t &message, bool received) {
  Serial.print(prefix);
  Serial.print(" ");
  Serial.print(messageTypeName(message.type));
  Serial.print(" #");
  Serial.print(message.msgId);
  Serial.print(" [");
  printConfig(message.config);
  Serial.print("] peer RSSI ");
  Serial.print(message.reportedRssi, 1);
  Serial.print(" dBm, peer SNR ");
  Serial.print(message.reportedSnr, 2);
  Serial.print(" dB");
  if (received) {
    Serial.print(" | received with RSSI ");
    Serial.print(message.rssi);
    Serial.print(" dBm, SNR ");
    Serial.print(message.snr, 2);
    Serial.print(" dB");
  }
  Serial.println();
}
