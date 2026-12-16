#ifndef OPTIMIZER_H
#define OPTIMIZER_H

#include <Arduino.h>
#include "lora_config.h"

// Calidad del enlace en los dos sentidos
typedef struct {
  float rssiAtMaster;  // Paquete del esclavo medido por el maestro
  float snrAtMaster;
  float rssiAtSlave;   // Paquete del maestro medido por el esclavo
  float snrAtSlave;
} LinkQuality_t;

bool linkQualityOk(const LinkQuality_t &quality);
void printLinkQuality(const LinkQuality_t &quality);

// Olvida las configuraciones descartadas y el historial
void optimizerReset();

// Marca una configuración para no volver a proponerla
void optimizerReject(const LoRaConfig_t &config);

// Guarda una configuración que ha funcionado antes de pasar a otra más rápida
void optimizerPushHistory(const LoRaConfig_t &config);

// Saca la última configuración que funcionó (SAFE_CONFIG si no queda ninguna)
LoRaConfig_t optimizerPopPrevious();
bool optimizerHasHistory();

// Busca, entre las configuraciones que difieren en un solo paso de la
// actual (más ancho de banda, menos SF o menos CR), la no descartada con
// menor tiempo en el aire. Devuelve false si ninguna mejora la actual
bool optimizerNextCandidate(const LoRaConfig_t &current, LoRaConfig_t &candidate);

// Propone la misma configuración con POWER_STEP_DB menos de potencia si
// el enlace tiene margen de sobra (ver POWER_DOWN_MARGIN_DB) y no se ha
// descartado. Devuelve false si no se puede bajar
bool optimizerLowerPower(const LoRaConfig_t &current, const LinkQuality_t &quality,
                         LoRaConfig_t &candidate);

// Propone una configuración más robusta que la actual: primero sube la
// potencia (no alarga el tiempo en el aire) hasta TXPOWER_LIMIT_DBM; si ya
// está al máximo, elige entre más SF, más CR o menos ancho de banda la no
// descartada con menor tiempo en el aire, sin pasar de REINFORCE_MAX_TOA_MS.
// Devuelve false si no queda ninguna
bool optimizerReinforce(const LoRaConfig_t &current, LoRaConfig_t &candidate);

#endif
