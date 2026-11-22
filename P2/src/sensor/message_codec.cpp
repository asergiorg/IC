#include "message_codec.h"
#include "can_link.h"
#include "../shared/message_format.h"

// Separa los 4 bytes de un comando del supervisor en sus campos.
// Devuelve false si el paquete no tiene la longitud de un comando.
bool decodeCommand(const uint8_t data[], uint8_t length, Command &command) {
  if (length != COMMAND_SIZE) return false;

  unpackCommand(data, command);
  return true;
}

// Envía la respuesta a un comando repitiendo sus campos y, si hubo fallo, activando el flag E
// con el identificador del error
void sendCommandResponse(const Command &command, bool isError, uint8_t errorId) {
  uint8_t data[COMMAND_SIZE];
  packCommandResponse(command, isError, errorId, data);
  canLinkSend(data, COMMAND_SIZE);
}

// Envía un paquete de inicio o de final de trama
static void sendFrameDelimiter(uint8_t marker, uint8_t frameType, uint8_t blocks) {
  uint8_t data[DELIMITER_SIZE];
  packFrameDelimiter(marker, frameType, blocks, data);
  canLinkSend(data, DELIMITER_SIZE);
}

// Envía el paquete que abre una trama de un tipo y con un número de bloques
void sendFrameStart(uint8_t frameType, uint8_t blocks) {
  sendFrameDelimiter(FRAME_START_MARKER, frameType, blocks);
}

// Envía el paquete que cierra una trama de un tipo y con un número de bloques
void sendFrameEnd(uint8_t frameType, uint8_t blocks) {
  sendFrameDelimiter(FRAME_END_MARKER, frameType, blocks);
}

// Envía un bloque de medición
void sendMeasurementBlock(uint8_t sensorId, uint8_t unit, uint16_t distance) {
  uint8_t data[MEASURE_BLOCK_SIZE];
  packMeasurementBlock(sensorId, unit, distance, data);
  canLinkSend(data, MEASURE_BLOCK_SIZE);
}

// Envía un bloque de la relación de sensores: su identificador y su dirección I2C
void sendSensorListBlock(uint8_t sensorId, uint8_t i2cAddress) {
  uint8_t data[SENSORS_BLOCK_SIZE];
  packSensorListBlock(sensorId, i2cAddress, data);
  canLinkSend(data, SENSORS_BLOCK_SIZE);
}

// Envía un bloque de status con la configuración de un sensor
void sendStatusBlock(uint8_t sensorId, uint8_t i2cAddress, uint8_t minDelayMs,
                     bool periodicActive, uint8_t unit, uint8_t periodMs) {
  StatusBlock status = {sensorId, i2cAddress, minDelayMs, periodicActive, unit, periodMs};

  uint8_t data[STATUS_BLOCK_SIZE];
  packStatusBlock(status, data);
  canLinkSend(data, STATUS_BLOCK_SIZE);
}