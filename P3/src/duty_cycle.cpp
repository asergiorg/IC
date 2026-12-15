#include "duty_cycle.h"
#include "settings.h"
#include "protocol.h"
#include <math.h>

uint32_t dutyCycleIntervalMs(float txTimeMs) {
  uint32_t interval = (uint32_t)ceilf(txTimeMs * DUTY_CYCLE_FACTOR);
  return interval < MIN_TX_INTERVAL_MS ? MIN_TX_INTERVAL_MS : interval;
}

uint32_t expectedTxIntervalMs(const LoRaConfig_t &config) {
  return dutyCycleIntervalMs(timeOnAirMs(config, PACKET_LENGTH));
}

void printTxReport(uint32_t txTimeMs, float expectedMs, uint32_t lapseMs) {
  Serial.print("----> TX completed in ");
  Serial.print(txTimeMs);
  Serial.print(" ms (theoretical ");
  Serial.print(expectedMs, 1);
  Serial.print(" ms). Duty cycle: ");
  if (lapseMs > 0) {
    Serial.print((100.0f * txTimeMs) / lapseMs, 2);
    Serial.println(" %");
  } else {
    Serial.println("-");
  }
}
