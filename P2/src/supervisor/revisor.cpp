#include <Arduino.h>
#include "revisor.h"
#include "frame_decoder.h"
#include "response_queue.h"
#include "string_manipulation.h"
#include "printer_manager.h"
#include "can_communications.h"
#include "token_classifyer.h"
#include "../shared/protocol.h"

#define MAX_TOKENS 4
#define QUIET_TIME_MS 100
#define FRAME_STALL_MS 1000
#define TOKEN_OK -1

static String lineBuffer;
static bool promptPending = false;
static uint32_t promptDeadline = 0;

// Se activa al enviar un comando y se desactiva cuando llega su respuesta (4 bytes)
static bool awaitingResponse = false;
static uint32_t responseDeadline = 0;

bool userIsTyping() {
  return lineBuffer.length() > 0;
}

void requestPrompt(uint32_t delayMs) {
  promptPending = true;
  promptDeadline = millis() + delayMs;
}

// Avisa si el sensor no ha contestado a tiempo al último comando enviado
static void checkResponseTimeout() {
  if (!awaitingResponse) return;
  if ((int32_t)(millis() - responseDeadline) < 0) return;

  awaitingResponse = false;
  Serial.println("Warning: no response from the sensor device (check the CAN connection and that it is powered)");
  requestPrompt(0);
}

void updatePrompt() {
  checkResponseTimeout();

  if (!promptPending || userIsTyping()) return;
  if ((int32_t)(millis() - promptDeadline) < 0) return;

  if (frameInProgress()) {
    if ((int32_t)(millis() - promptDeadline) > FRAME_STALL_MS) {
      Serial.println("Warning: frame not completed, discarded");
      resetFrameState();
    }
    return;
  }

  Serial.print("> ");
  promptPending = false;
}

bool readKeyboard(String &line) {
  while (Serial.available()) {
    char c = Serial.read();

    if (c == '\r') continue;

    if (promptPending && c != '\n') {
      Serial.print("> ");
      promptPending = false;
    }

    if (c == '\n') {
      line = lineBuffer;
      line.trim();
      lineBuffer = "";
      Serial.println();
      return true;
    }

    if (c == 0x08 || c == 0x7F) {
      if (lineBuffer.length() > 0) {
        lineBuffer.remove(lineBuffer.length() - 1);
        Serial.print("\b \b");
      }
      continue;
    }

    lineBuffer += c;
    Serial.print(c);
  }
  return false;
}

// Comprueba un token del comando y, si es válido, lo guarda en su campo del comando.
// Devuelve TOKEN_OK o el identificador del error que hay que mostrar.
int classifyToken(const String &token, int index, Command &command) {
  switch (index) {
    case 0:
      if (token != "us") return ERR_COMMAND_NOT_FOUND;
      command.operation = OP_US;
      return TOKEN_OK;

    case 1: {
      if (!isNumber(token)) return ERROR_INVALID_SENSOR;
      long sensor = token.toInt();
      if (sensor < 0 || sensor > 255) return ERROR_INVALID_SENSOR;
      command.sensorId = (uint8_t)sensor;
      return TOKEN_OK;
    }

    case 2: {
      uint8_t parameter = getFirstParameterValue(token);
      if (parameter == PARAM_NONE) return ERR_COMMAND_NOT_FOUND;
      command.firstParameter = parameter;
      return TOKEN_OK;
    }

    case 3: {
      if (command.firstParameter == PARAM_ON || command.firstParameter == PARAM_DELAY) {
        if (!isNumber(token)) return ERROR_INVALID_VALUE;
        long value = token.toInt();
        if (value < 0 || value > 255) return ERROR_INVALID_VALUE;
        command.value = (uint8_t)value;
        return TOKEN_OK;
      }
      if (command.firstParameter == PARAM_UNIT) {
        if (token != "inc" && token != "cm" && token != "ms" && token != "us") return ERROR_INVALID_UNIT;
        command.secondParameter = getSecondParameterValue(token);
        return TOKEN_OK;
      }
      return ERR_COMMAND_NOT_FOUND;
    }
  }
  return ERR_COMMAND_NOT_FOUND;
}

static bool isValidTokenCount(const Command &command, int numberOfTokens) {
  if (numberOfTokens == 1) return true;

  uint8_t first = command.firstParameter;
  if (first == PARAM_ON || first == PARAM_DELAY || first == PARAM_UNIT) return numberOfTokens == 4;
  return numberOfTokens == 3;
}

static bool sendUsCommand(String command) {
  command.trim();
  String separatedCommand[MAX_TOKENS];
  int numberOfTokens = separate(command, separatedCommand, MAX_TOKENS);
  Command message = {};

  for (int index = 0; index < numberOfTokens; index++) {
    int error = classifyToken(separatedCommand[index], index, message);
    if (error != TOKEN_OK) {
      printErrorMessage(error);
      return false;
    }
  }

  if (!isValidTokenCount(message, numberOfTokens)) {
    printErrorMessage(ERR_COMMAND_NOT_FOUND);
    return false;
  }

  send(message);
  awaitingResponse = true;
  responseDeadline = millis() + RESPONSE_TIMEOUT_MS;
  return true;
}

bool processCommand(String command) {
  if (command == "") return false;

  if (command == "help") {
    printHelpCommand();
    return false;
  }
  if (command == "us" || command.startsWith("us ")) {
    return sendUsCommand(command);
  }
  printErrorMessage(ERR_COMMAND_NOT_FOUND);
  return false;
}

void printPendingResponses() {
  CanPacket packet;
  bool printed = false;

  while (popPacket(packet)) {
    if (packet.length == COMMAND_SIZE) awaitingResponse = false;
    readResponse(packet);
    printed = true;
  }

  uint16_t dropped = takeDroppedMessages();
  if (dropped) {
    Serial.println("Warning: " + String(dropped) + " CAN packets lost");
    printed = true;
  }

  if (printed) requestPrompt(QUIET_TIME_MS);
}