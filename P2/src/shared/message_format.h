#ifndef MESSAGE_FORMAT_H
#define MESSAGE_FORMAT_H

#include <Arduino.h>
#include "protocol.h"

// Configuración de un sensor tal como viaja en un bloque de status
struct StatusBlock {
  uint8_t sensorId;
  uint8_t i2cAddress;
  uint8_t minDelayMs;
  bool    periodic;
  uint8_t unit;
  uint8_t periodMs;
};

// Cada pareja pack/unpack es la operación inversa de la otra: pack rellena los bytes
// de un paquete a partir de sus campos y unpack recupera los campos a partir de los bytes.
// Solo trabajan con los bits del formato; enviar o recibir el paquete es cosa de cada lado.

void packCommand(const Command &command, uint8_t data[]);
void unpackCommand(const uint8_t data[], Command &command);

void packCommandResponse(const Command &command, bool isError, uint8_t errorId, uint8_t data[]);
void unpackCommandResponse(const uint8_t data[], Command &command, bool &isError, uint8_t &errorId);

void packFrameDelimiter(uint8_t marker, uint8_t frameType, uint8_t blocks, uint8_t data[]);
void unpackFrameDelimiter(const uint8_t data[], uint8_t &marker, uint8_t &frameType, uint8_t &blocks);

void packMeasurementBlock(uint8_t sensorId, uint8_t unit, uint16_t distance, uint8_t data[]);
void unpackMeasurementBlock(const uint8_t data[], uint8_t &sensorId, uint8_t &unit, uint16_t &distance);

void packSensorListBlock(uint8_t sensorId, uint8_t i2cAddress, uint8_t data[]);
void unpackSensorListBlock(const uint8_t data[], uint8_t &sensorId, uint8_t &i2cAddress);

void packStatusBlock(const StatusBlock &status, uint8_t data[]);
void unpackStatusBlock(const uint8_t data[], StatusBlock &status);

#endif