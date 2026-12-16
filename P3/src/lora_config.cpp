#include "lora_config.h"
#include "settings.h"
#include <math.h>

const double BANDWIDTH_HZ[BW_INDEX_MAX + 1] = {7.8E3, 10.4E3, 15.6E3, 20.8E3, 31.25E3,
                                               41.7E3, 62.5E3, 125E3, 250E3, 500E3};

bool configIsValid(const LoRaConfig_t &config) {
  return config.bandwidth_index <= BW_INDEX_MAX &&
         config.spreadingFactor >= SF_MIN && config.spreadingFactor <= SF_MAX &&
         config.codingRate >= CR_MIN && config.codingRate <= CR_MAX &&
         config.txPower >= TXPOWER_MIN && config.txPower <= TXPOWER_MAX;
}

bool configEquals(const LoRaConfig_t &a, const LoRaConfig_t &b) {
  return a.bandwidth_index == b.bandwidth_index &&
         a.spreadingFactor == b.spreadingFactor &&
         a.codingRate == b.codingRate &&
         a.txPower == b.txPower;
}

bool usesImplicitHeader(const LoRaConfig_t &config) {
  return config.spreadingFactor == 6;
}

uint16_t configPack(const LoRaConfig_t &config) {
  return ((uint16_t)(config.bandwidth_index & 0x0F) << 10) |
         ((uint16_t)((config.spreadingFactor - SF_MIN) & 0x07) << 7) |
         ((uint16_t)((config.codingRate - CR_MIN) & 0x03) << 5) |
         ((uint16_t)((config.txPower - TXPOWER_MIN) & 0x1F));
}

LoRaConfig_t configUnpack(uint16_t bits) {
  LoRaConfig_t config;
  config.bandwidth_index = (bits >> 10) & 0x0F;
  config.spreadingFactor = SF_MIN + ((bits >> 7) & 0x07);
  config.codingRate      = CR_MIN + ((bits >> 5) & 0x03);
  config.txPower         = TXPOWER_MIN + (bits & 0x1F);
  return config;
}

float timeOnAirMs(const LoRaConfig_t &config, uint8_t packetLength) {
  const int sf = config.spreadingFactor;
  const float symbolMs = (float)(1UL << sf) / (float)BANDWIDTH_HZ[config.bandwidth_index] * 1000.0f;

  // Optimización para tasas bajas: la librería la activa con este mismo
  // criterio (duración de símbolo truncada a ms mayor que 16)
  const int lowDataRate = ((long)symbolMs > 16) ? 1 : 0;
  const int crc = LORA_CRC_ENABLED ? 1 : 0;
  const int implicitHeader = usesImplicitHeader(config) ? 1 : 0;

  const float preambleMs = (LORA_PREAMBLE_LENGTH + 4.25f) * symbolMs;

  const int numerator   = 8 * packetLength - 4 * sf + 28 + 16 * crc - 20 * implicitHeader;
  const int denominator = 4 * (sf - 2 * lowDataRate);
  int blocks = (int)ceilf((float)numerator / denominator);
  if (blocks < 0) blocks = 0;
  const int payloadSymbols = 8 + blocks * config.codingRate;

  return preambleMs + payloadSymbols * symbolMs;
}

void printConfig(const LoRaConfig_t &config) {
  Serial.print("BW ");
  Serial.print(BANDWIDTH_HZ[config.bandwidth_index] / 1000.0, 2);
  Serial.print(" kHz, SF ");
  Serial.print(config.spreadingFactor);
  Serial.print(", CR 4/");
  Serial.print(config.codingRate);
  Serial.print(", TxPwr ");
  Serial.print(config.txPower);
  Serial.print(" dBm");
}
