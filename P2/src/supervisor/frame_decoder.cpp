#include "frame_decoder.h"
#include "printer_manager.h"
#include "token_classifyer.h"
#include "../shared/message_format.h"

static bool    inFrame = false;
static uint8_t frameType = 0;
static uint8_t expectedBlocks = 0;
static uint8_t receivedBlocks = 0;

static const char *frameName(uint8_t type) {
  switch (type) {
    case FRAME_SENSORS:  return "sensors";
    case FRAME_ONE_SHOT: return "one-shot";
    case FRAME_PERIODIC: return "periodic";
    case FRAME_STATUS:   return "status";
    default:             return "unknown";
  }
}

void resetFrameState() {
  inFrame = false;
  receivedBlocks = 0;
  expectedBlocks = 0;
}

bool frameInProgress() {
  return inFrame;
}

static void readCommandResponse(const CanPacket &p) {
  Command command;
  bool isError;
  uint8_t errorId;
  unpackCommandResponse(p.data, command, isError, errorId);

  String operation = (command.operation == OP_US) ? "us" : "help";
  String firstParameter = getFirstParameter(command.firstParameter);
  // El segundo parámetro solo es una unidad en el comando "unit"
  String secondParameter = (command.firstParameter == PARAM_UNIT) ? getSecondParameter(command.secondParameter) : String("");

  // Solo se añaden los parámetros que existen, para no dejar espacios de más
  String decodification = operation;
  if (firstParameter != "")  decodification = decodification + " " + firstParameter;
  if (secondParameter != "") decodification = decodification + " " + secondParameter;

  if (isError) {
    Serial.println(decodification + " went wrong on sensor " + String(command.sensorId));
    printErrorMessage(errorId);
  } else {
    Serial.println(decodification + " successfully executed on sensor " + String(command.sensorId));
  }
}

static void readFrameDelimiter(const CanPacket &p) {
  uint8_t marker, type, blocks;
  unpackFrameDelimiter(p.data, marker, type, blocks);

  if (marker == FRAME_START_MARKER) {
    if (inFrame) Serial.println("Warning: frame starting without ending the previous one");

    inFrame = true;
    frameType = type;
    expectedBlocks = blocks;
    receivedBlocks = 0;
    Serial.println(String("[") + frameName(type) + "] " + String(blocks) + " block(s):");

  } else if (marker == FRAME_END_MARKER) {
    if (!inFrame) {
      Serial.println("Warning: ending frame without starting");
      return;
    }
    if (type != frameType) Serial.println("Warning: type ending frame does not match with the type of the starting frame");
    if (blocks != receivedBlocks || blocks != expectedBlocks) {
      Serial.println("Warning: expected " + String(expectedBlocks) +
                     " blocks, received " + String(receivedBlocks) +
                     " (ending frame indicates " + String(blocks) + ")");
    }
    resetFrameState();

  } else {
    Serial.println("Warning: unknown frame indicator");
  }
}

static void readDataBlock(const CanPacket &p) {
  if (!inFrame) {
    Serial.println("Warning: data blocks received out of frame");
    return;
  }
  receivedBlocks++;

  if (frameType == FRAME_SENSORS) {
    if (p.length != SENSORS_BLOCK_SIZE) {
      Serial.println("Warning: wrong sensor block size");
      return;
    }
    uint8_t sensorId, i2c;
    unpackSensorListBlock(p.data, sensorId, i2c);
    Serial.println("  Sensor " + String(sensorId) + " | I2C 0x" + String(i2c, HEX));

  } else if (frameType == FRAME_STATUS) {
    if (p.length != STATUS_BLOCK_SIZE) {
      Serial.println("Warning: wrong status block size");
      return;
    }
    StatusBlock status;
    unpackStatusBlock(p.data, status);

    String periodicityStatus = status.periodic ? "enabled" : "disabled";
    String transformedUnit = getSecondParameter(status.unit);

    Serial.println("--------------- SENSOR: " + String(status.sensorId) + " ---------------");
    Serial.println("I2C Address: 0x" + String(status.i2cAddress, HEX));
    Serial.println("Minimum delay: " + String(status.minDelayMs) + "ms");
    Serial.println("Measurements units: " + transformedUnit);
    Serial.println("Periodicity: " + periodicityStatus);
    if (status.periodic) Serial.println("Period: " + String(status.periodMs) + "ms");
    Serial.println();

  } else {
    if (p.length != MEASURE_BLOCK_SIZE) {
      Serial.println("Warning: wrong measurement block size");
      return;
    }
    uint8_t sensorId, unit;
    uint16_t distance;
    unpackMeasurementBlock(p.data, sensorId, unit, distance);

    Serial.println("  Sensor " + String(sensorId) + ": " +
                   String(distance) + " " + getSecondParameter(unit));
  }
}

void readResponse(const CanPacket &p) {
  switch (p.length) {
    case COMMAND_SIZE:
      readCommandResponse(p);
      break;
    case DELIMITER_SIZE:
      readFrameDelimiter(p);
      break;
    case SENSORS_BLOCK_SIZE:
    case STATUS_BLOCK_SIZE:
      readDataBlock(p);
      break;
    default:
      Serial.println("Warning: CAN packet of " + String(p.length) + " unrecognized bytes");
  }
}