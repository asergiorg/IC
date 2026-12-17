#include "protocol.h"
#include "settings.h"
#include <math.h>

// Anchura de cada campo del paquete, en el orden en que se transmiten
static const uint8_t PAIR_BITS = 8;
static const uint8_t TYPE_BITS = 3;
static const uint8_t ID_BITS   = 8;
static const uint8_t RSSI_BITS = 7;
static const uint8_t SNR_BITS  = 8;
static_assert(PAIR_BITS + TYPE_BITS + ID_BITS + CONFIG_BITS + RSSI_BITS + SNR_BITS == 8 * PACKET_LENGTH,
              "Los campos deben ocupar exactamente el paquete");

// RSSI en [-127, 0] dBm con resolución de 1 dB, la que da la librería
static uint8_t encodeRssi(float rssi) {
  int value = (int)lroundf(-rssi);
  if (value < 0) value = 0;
  if (value > 127) value = 127;
  return (uint8_t)value;
}

static float decodeRssi(uint8_t value) {
  return -(float)value;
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

// Añade un campo por la derecha / lo extrae por la izquierda del paquete,
// que se maneja como un entero de 48 bits
static void putBits(uint64_t &bits, uint32_t value, uint8_t width) {
  bits = (bits << width) | (value & ((1UL << width) - 1));
}

static uint32_t takeBits(uint64_t &bits, uint8_t &remaining, uint8_t width) {
  remaining -= width;
  return (uint32_t)(bits >> remaining) & ((1UL << width) - 1);
}

void buildPacket(const Message_t &message, uint8_t packet[PACKET_LENGTH]) {
  uint64_t bits = 0;
  putBits(bits, PAIR_ID, PAIR_BITS);
  putBits(bits, message.type, TYPE_BITS);
  putBits(bits, message.msgId, ID_BITS);
  putBits(bits, configPack(message.config), CONFIG_BITS);
  putBits(bits, encodeRssi(message.reportedRssi), RSSI_BITS);
  putBits(bits, encodeSnr(message.reportedSnr), SNR_BITS);

  // Byte más significativo primero
  for (int8_t i = PACKET_LENGTH - 1; i >= 0; i--) {
    packet[i] = bits & 0xFF;
    bits >>= 8;
  }
}

bool parseMessage(const RawPacket_t &packet, Message_t &message) {
  if (packet.length != PACKET_LENGTH) {
    Serial.print("Receiving error: unexpected packet size ");
    Serial.println(packet.length);
    return false;
  }

  uint64_t bits = 0;
  for (uint8_t i = 0; i < PACKET_LENGTH; i++) {
    bits = (bits << 8) | packet.data[i];
  }
  uint8_t remaining = 8 * PACKET_LENGTH;

  // Antes que nada, descartar lo que no venga de la otra mitad de la pareja
  uint8_t pairId = takeBits(bits, remaining, PAIR_BITS);
  if (pairId != PAIR_ID) {
    Serial.print("Receiving error: packet from another pair (Id 0x");
    Serial.print(pairId, HEX);
    Serial.println(")");
    return false;
  }

  uint8_t type = takeBits(bits, remaining, TYPE_BITS);
  if (type < MSG_PROBE || type > MSG_CONFIG_NACK) {
    Serial.print("Receiving error: unknown message type ");
    Serial.println(type);
    return false;
  }

  message.type         = type;
  message.msgId        = takeBits(bits, remaining, ID_BITS);
  message.config       = configUnpack(takeBits(bits, remaining, CONFIG_BITS));
  message.reportedRssi = decodeRssi(takeBits(bits, remaining, RSSI_BITS));
  message.reportedSnr  = decodeSnr(takeBits(bits, remaining, SNR_BITS));
  message.rssi         = packet.rssi;
  message.snr          = packet.snr;

  // Sin direcciones, comprobar los rangos ayuda a descartar paquetes
  // ajenos. CONFIG_REQ y CONFIG_NACK pueden llevar una configuración no
  // válida: el esclavo la rechaza con un NACK que la repite
  bool mayBeInvalid = (type == MSG_CONFIG_REQ || type == MSG_CONFIG_NACK);
  if (!mayBeInvalid && !configIsValid(message.config)) {
    Serial.println("Receiving error: configuration out of range");
    return false;
  }
  return true;
}

bool sentByMaster(uint8_t type) {
  return type == MSG_PROBE || type == MSG_CONFIG_REQ;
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
