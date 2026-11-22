#include "srf02.h"
#include "../shared/protocol.h"
#include <Wire.h>

// Registros del SRF02
static const uint8_t REG_COMMAND    = 0x00;
static const uint8_t REG_RANGE_HIGH = 0x02;  // el byte bajo está en el 0x03

// Comandos de medida real
static const uint8_t CMD_RANGE_INCHES = 0x50;
static const uint8_t CMD_RANGE_CM     = 0x51;
static const uint8_t CMD_RANGE_MICROS = 0x52;

// Indica si hay un dispositivo que responda (ACK) en la dirección I2C indicada
bool srf02IsPresent(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

// Ordena al sensor iniciar una medida en la unidad pedida.
// El resultado se lee pasado SRF02_RANGING_TIME_MS. Devuelve false si falla el I2C.
bool srf02StartRanging(uint8_t address, uint8_t unit) {
  uint8_t command;
  switch (unit) {
    case UNIT_INC: command = CMD_RANGE_INCHES; break;
    case UNIT_CM:  command = CMD_RANGE_CM;     break;
    default:       command = CMD_RANGE_MICROS; break;  // UNIT_US y UNIT_MS: el sensor solo mide el tiempo en microsegundos
  }

  Wire.beginTransmission(address);
  Wire.write(REG_COMMAND);
  Wire.write(command);
  return Wire.endTransmission() == 0;
}

// Lee el resultado de la última medida (2 bytes). Devuelve false si falla el I2C.
bool srf02ReadRange(uint8_t address, uint16_t &range) {
  Wire.beginTransmission(address);
  Wire.write(REG_RANGE_HIGH);
  if (Wire.endTransmission() != 0) return false;

  if (Wire.requestFrom(address, (uint8_t)2) != 2) return false;

  // Se leen en variables aparte porque el orden de evaluación de dos read() en una expresión no está definido
  uint8_t high = Wire.read();
  uint8_t low  = Wire.read();
  range = ((uint16_t)high << 8) | low;
  return true;
}