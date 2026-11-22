#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <Arduino.h>

// Constantes del protocolo CAN comunes al dispositivo sensor y al supervisor

// Identificadores CAN estándar (11 bits)
const uint32_t COMMAND_CAN_ID  = 0x12;  // supervisor -> sensor
const uint32_t RESPONSE_CAN_ID = 0x13;  // sensor -> supervisor

// Tamaño en bytes de cada tipo de paquete CAN
const uint8_t COMMAND_SIZE       = 4;  // comando y respuesta a un comando
const uint8_t DELIMITER_SIZE     = 2;  // inicio y final de trama
const uint8_t SENSORS_BLOCK_SIZE = 3;  // bloque de la relación de sensores
const uint8_t MEASURE_BLOCK_SIZE = 3;  // bloque de medida
const uint8_t STATUS_BLOCK_SIZE  = 5;  // bloque de status

// Código de operación (primer byte del comando)
const uint8_t OP_HELP = 0x00;
const uint8_t OP_US   = 0x01;

// Primer parámetro (4 bits)
const uint8_t PARAM_NONE     = 0x0;
const uint8_t PARAM_ON       = 0x1;
const uint8_t PARAM_DELAY    = 0x4;
const uint8_t PARAM_UNIT     = 0x7;
const uint8_t PARAM_ONE_SHOT = 0x8;
const uint8_t PARAM_STATUS   = 0xD;
const uint8_t PARAM_OFF      = 0xE;

// Unidades de medida (2 bits)
const uint8_t UNIT_US  = 0x0;
const uint8_t UNIT_INC = 0x1;
const uint8_t UNIT_CM  = 0x2;
const uint8_t UNIT_MS  = 0x3;

// Marcadores de inicio y final de trama (4 bits)
const uint8_t FRAME_START_MARKER = 0xF;
const uint8_t FRAME_END_MARKER   = 0x0;

// Tipos de trama (2 bits)
const uint8_t FRAME_SENSORS  = 0x0;  // relación de sensores (comando "us")
const uint8_t FRAME_ONE_SHOT = 0x1;
const uint8_t FRAME_PERIODIC = 0x2;
const uint8_t FRAME_STATUS   = 0x3;

// Identificadores de error de las respuestas del sensor.
// El 2 no se usa: ningún valor de los campos del comando puede ser inválido.
const uint8_t ERR_COMMAND_NOT_FOUND     = 0;
const uint8_t ERR_UNKNOWN_SENSOR        = 1;
const uint8_t ERR_I2C                   = 3;
const uint8_t ERR_DELAY_TOO_SHORT       = 4;
const uint8_t ERR_PERIOD_TOO_SHORT      = 5;
const uint8_t ERR_PERIOD_NOT_ACHIEVABLE = 6;

// Comando separado en sus campos
struct Command {
  uint8_t operation;
  uint8_t sensorId;
  uint8_t firstParameter;
  uint8_t secondParameter;
  uint8_t value;
};

#endif