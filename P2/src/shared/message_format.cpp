#include "message_format.h"

// Escribe en data (4 bytes) el comando del supervisor.
// Formato (32 bits):
// | operación (8) | sensor (8) | 1er parám. (4) | 2º parám. (4) | valor en ms (8) |
void packCommand(const Command &command, uint8_t data[]) {
  data[0] = command.operation;
  data[1] = command.sensorId;
  data[2] = (command.firstParameter << 4) | (command.secondParameter & 0x0F);
  data[3] = command.value;
}

// Separa los 4 bytes de un comando en sus campos
void unpackCommand(const uint8_t data[], Command &command) {
  command.operation       = data[0];
  command.sensorId        = data[1];
  command.firstParameter  = data[2] >> 4;
  command.secondParameter = data[2] & 0x03;  // formato XX01, solo importan 2 bits
  command.value           = data[3];
}

// Escribe en data (4 bytes) la respuesta a un comando: repite sus campos y, si hubo fallo,
// activa el flag E y añade el identificador del error.
// Formato (32 bits):
// | operación (8) | sensor (8) | 1er parám. (4) | E (1) | 2º parám. (3) | id error (8) |
void packCommandResponse(const Command &command, bool isError, uint8_t errorId, uint8_t data[]) {
  data[0] = command.operation;
  data[1] = command.sensorId;
  data[2] = (command.firstParameter << 4) |
            (isError ? 0x08 : 0x00) |
            (command.secondParameter & 0x07);
  data[3] = isError ? errorId : 0;
}

// Separa los 4 bytes de una respuesta a un comando en sus campos.
// El campo value no viaja en la respuesta, así que se deja a 0.
void unpackCommandResponse(const uint8_t data[], Command &command, bool &isError, uint8_t &errorId) {
  command.operation       = data[0];
  command.sensorId        = data[1];
  command.firstParameter  = data[2] >> 4;
  command.secondParameter = data[2] & 0x07;
  command.value           = 0;
  isError                 = (data[2] >> 3) & 0x1;
  errorId                 = data[3];
}

// Escribe en data (2 bytes) un paquete de inicio o de final de trama.
// Formato (16 bits):
// | marcador (4) | tipo (4, formato XXtt) | bloques de datos (8) |
void packFrameDelimiter(uint8_t marker, uint8_t frameType, uint8_t blocks, uint8_t data[]) {
  data[0] = (marker << 4) | (frameType & 0x03);
  data[1] = blocks;
}

// Separa los 2 bytes de un inicio o final de trama en sus campos
void unpackFrameDelimiter(const uint8_t data[], uint8_t &marker, uint8_t &frameType, uint8_t &blocks) {
  marker    = data[0] >> 4;
  frameType = data[0] & 0x03;
  blocks    = data[1];
}

// Escribe en data (3 bytes) un bloque de medición. La distancia ocupa 16 bits, igual que
// el registro del SRF02. El identificador del sensor solo tiene 6 bits (0-63).
// Formato (24 bits):
// | sensor (6) | unidad (2) | distancia (16) |
void packMeasurementBlock(uint8_t sensorId, uint8_t unit, uint16_t distance, uint8_t data[]) {
  data[0] = (sensorId << 2) | (unit & 0x03);
  data[1] = distance >> 8;
  data[2] = distance & 0xFF;
}

// Separa los 3 bytes de un bloque de medición en sus campos
void unpackMeasurementBlock(const uint8_t data[], uint8_t &sensorId, uint8_t &unit, uint16_t &distance) {
  sensorId = data[0] >> 2;
  unit     = data[0] & 0x03;
  distance = ((uint16_t)data[1] << 8) | data[2];
}

// Escribe en data (3 bytes) un bloque de la relación de sensores: su identificador y su
// dirección I2C. El último byte es de relleno: así el bloque mide 3 bytes y no se confunde
// con un inicio o final de trama (2 bytes).
// Formato (24 bits):
// | sensor (8) | dirección I2C (8) | relleno (8) |
void packSensorListBlock(uint8_t sensorId, uint8_t i2cAddress, uint8_t data[]) {
  data[0] = sensorId;
  data[1] = i2cAddress;
  data[2] = 0x00;
}

// Separa los 3 bytes de un bloque de la relación de sensores en sus campos
void unpackSensorListBlock(const uint8_t data[], uint8_t &sensorId, uint8_t &i2cAddress) {
  sensorId   = data[0];
  i2cAddress = data[1];
}

// Escribe en data (5 bytes) un bloque de status con la configuración de un sensor.
// Formato (40 bits):
// | sensor (8) | dirección I2C (8) | retardo mínimo (8) | XXXXX (5) | F (1) | unidad (2) | periodo (8) |
void packStatusBlock(const StatusBlock &status, uint8_t data[]) {
  data[0] = status.sensorId;
  data[1] = status.i2cAddress;
  data[2] = status.minDelayMs;
  data[3] = (status.periodic ? 0x04 : 0x00) | (status.unit & 0x03);
  data[4] = status.periodMs;
}

// Separa los 5 bytes de un bloque de status en sus campos
void unpackStatusBlock(const uint8_t data[], StatusBlock &status) {
  status.sensorId   = data[0];
  status.i2cAddress = data[1];
  status.minDelayMs = data[2];
  status.periodic   = (data[3] >> 2) & 0x1;
  status.unit       = data[3] & 0x03;
  status.periodMs   = data[4];
}