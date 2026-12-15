#include "optimizer.h"
#include "settings.h"
#include "protocol.h"
#include <string.h>

// Una posición por cada combinación de BW, SF y CR
static const uint16_t SF_COUNT     = SF_MAX - SF_MIN + 1;
static const uint16_t CR_COUNT     = CR_MAX - CR_MIN + 1;
static const uint16_t CONFIG_SPACE = (BW_INDEX_MAX + 1) * SF_COUNT * CR_COUNT;
static uint8_t rejected[(CONFIG_SPACE + 7) / 8];

// Pila de configuraciones que han funcionado, para poder retroceder
static const uint8_t HISTORY_SIZE = 24;
static LoRaConfig_t history[HISTORY_SIZE];
static uint8_t historyCount = 0;

static uint16_t configIndex(const LoRaConfig_t &config) {
  return (config.bandwidth_index * SF_COUNT + (config.spreadingFactor - SF_MIN)) * CR_COUNT +
         (config.codingRate - CR_MIN);
}

static bool isRejected(const LoRaConfig_t &config) {
  uint16_t index = configIndex(config);
  return rejected[index / 8] & (1 << (index % 8));
}

bool linkQualityOk(const LinkQuality_t &quality) {
  return quality.rssiAtMaster >= RSSI_THRESHOLD_DBM && quality.rssiAtSlave >= RSSI_THRESHOLD_DBM &&
         quality.snrAtMaster >= SNR_THRESHOLD_DB && quality.snrAtSlave >= SNR_THRESHOLD_DB;
}

void printLinkQuality(const LinkQuality_t &quality) {
  Serial.print("Link quality -> slave->master: RSSI ");
  Serial.print(quality.rssiAtMaster, 1);
  Serial.print(" dBm, SNR ");
  Serial.print(quality.snrAtMaster, 2);
  Serial.print(" dB | master->slave: RSSI ");
  Serial.print(quality.rssiAtSlave, 1);
  Serial.print(" dBm, SNR ");
  Serial.print(quality.snrAtSlave, 2);
  Serial.print(" dB | thresholds: RSSI >= ");
  Serial.print(RSSI_THRESHOLD_DBM, 1);
  Serial.print(" dBm, SNR >= ");
  Serial.print(SNR_THRESHOLD_DB, 1);
  Serial.println(" dB");
}

void optimizerReset() {
  memset(rejected, 0, sizeof(rejected));
  historyCount = 0;
}

void optimizerReject(const LoRaConfig_t &config) {
  if (!configIsValid(config)) return;
  uint16_t index = configIndex(config);
  rejected[index / 8] |= (1 << (index % 8));
}

void optimizerPushHistory(const LoRaConfig_t &config) {
  if (historyCount == HISTORY_SIZE) {
    // Pila llena: se olvida la más antigua
    memmove(&history[0], &history[1], (HISTORY_SIZE - 1) * sizeof(LoRaConfig_t));
    historyCount--;
  }
  history[historyCount++] = config;
}

LoRaConfig_t optimizerPopPrevious() {
  if (historyCount == 0) return SAFE_CONFIG;
  return history[--historyCount];
}

bool optimizerNextCandidate(const LoRaConfig_t &current, LoRaConfig_t &candidate) {
  LoRaConfig_t neighbours[3];
  uint8_t count = 0;

  if (current.bandwidth_index < BW_INDEX_MAX) {
    neighbours[count] = current;
    neighbours[count++].bandwidth_index++;
  }
  if (current.spreadingFactor > SF_MIN) {
    neighbours[count] = current;
    neighbours[count++].spreadingFactor--;
  }
  if (current.codingRate > CR_MIN) {
    neighbours[count] = current;
    neighbours[count++].codingRate--;
  }

  float bestMs = timeOnAirMs(current, PACKET_LENGTH);
  bool found = false;
  for (uint8_t i = 0; i < count; i++) {
    if (!configIsValid(neighbours[i]) || isRejected(neighbours[i])) continue;
    float toaMs = timeOnAirMs(neighbours[i], PACKET_LENGTH);
    if (toaMs < bestMs) {
      bestMs = toaMs;
      candidate = neighbours[i];
      found = true;
    }
  }
  return found;
}
