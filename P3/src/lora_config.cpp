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

void configPack(const LoRaConfig_t &config, uint8_t out[2]) {
  out[0] = (config.bandwidth_index << 4) | ((config.spreadingFactor - 6) << 1);
  out[1] = ((config.codingRate - 5) << 6) | ((config.txPower - 2) << 1);
}

LoRaConfig_t configUnpack(const uint8_t in[2]) {
  LoRaConfig_t config;
  config.bandwidth_index = in[0] >> 4;
  config.spreadingFactor = 6 + ((in[0] & 0x0F) >> 1);
  config.codingRate      = 5 + (in[1] >> 6);
  config.txPower         = 2 + ((in[1] & 0x3F) >> 1);
  return config;
}

float timeOnAirMs(const LoRaConfig_t &config, uint8_t packetLength) {
  const int sf = config.spreadingFactor;
  const float symbolMs = (float)(1UL << sf) / (float)BANDWIDTH_HZ[config.bandwidth_index] * 1000.0f;

  // Optimización para tasas bajas: la librería la activa con este mismo
  // criterio (duración de símbolo truncada a ms mayor que 16)
  const int lowDataRate = ((long)symbolMs > 16) ? 1 : 0;
  const int crc = LORA_CRC_ENABLED ? 1 : 0;
  const int implicitHeader = 0;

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
