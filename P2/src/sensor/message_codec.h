#ifndef MESSAGE_CODEC_H
#define MESSAGE_CODEC_H

#include <Arduino.h>
#include "../shared/protocol.h"

bool decodeCommand(const uint8_t data[], uint8_t length, Command &command);

void sendCommandResponse(const Command &command, bool isError, uint8_t errorId);
void sendFrameStart(uint8_t frameType, uint8_t blocks);
void sendFrameEnd(uint8_t frameType, uint8_t blocks);
void sendMeasurementBlock(uint8_t sensorId, uint8_t unit, uint16_t distance);
void sendSensorListBlock(uint8_t sensorId, uint8_t i2cAddress);
void sendStatusBlock(uint8_t sensorId, uint8_t i2cAddress, uint8_t minDelayMs,
                     bool periodicActive, uint8_t unit, uint8_t periodMs);

#endif