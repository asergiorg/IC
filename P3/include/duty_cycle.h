#ifndef DUTY_CYCLE_H
#define DUTY_CYCLE_H

#include <Arduino.h>
#include "lora_config.h"

// Separación mínima entre el inicio de dos transmisiones para respetar el
// duty cycle, dada la duración de la primera
uint32_t dutyCycleIntervalMs(float txTimeMs);

// Separación esperada entre los mensajes del protocolo con una configuración
uint32_t expectedTxIntervalMs(const LoRaConfig_t &config);

// Muestra la duración medida y teórica de una transmisión y el duty cycle
// respecto a la transmisión anterior
void printTxReport(uint32_t txTimeMs, float expectedMs, uint32_t lapseMs);

#endif
