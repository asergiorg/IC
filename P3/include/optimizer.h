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

// Busca, entre las configuraciones que difieren en un solo paso de la
// actual (más ancho de banda, menos SF o menos CR), la no descartada con
// menor tiempo en el aire. Devuelve false si ninguna mejora la actual
bool optimizerNextCandidate(const LoRaConfig_t &current, LoRaConfig_t &candidate);

#endif
