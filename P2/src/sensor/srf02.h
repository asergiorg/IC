#ifndef SRF02_H
#define SRF02_H

#include <Arduino.h>

// Espera tras iniciar el bus I2C antes de hablar con los sensores
const uint8_t SRF02_INIT_DELAY_MS = 100;

// Tiempo que necesita el SRF02 para completar una medida
const uint8_t SRF02_RANGING_TIME_MS = 70;

bool srf02IsPresent(uint8_t address);
bool srf02StartRanging(uint8_t address, uint8_t unit);
bool srf02ReadRange(uint8_t address, uint16_t &range);

#endif