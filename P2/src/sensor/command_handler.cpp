#include "command_handler.h"
#include "../shared/protocol.h"
#include "can_link.h"
#include "message_codec.h"
#include "sensor_manager.h"
#include "srf02.h"

// Comprueba que el sensor responde por I2C. Si no responde, contesta con error y devuelve false
static bool checkSensorResponds(const Command &command, const Sensor &sensor) {
  if (srf02IsPresent(sensor.i2cAddress)) return true;

  sendCommandResponse(command, true, ERR_I2C);
  return false;
}

// Valida y aplica un comando ya decodificado, y responde al supervisor con la confirmación
// o con el error correspondiente
static void executeCommand(const Command &command) {
  // "help" lo resuelve el supervisor; cualquier otra operación no existe
  if (command.operation != OP_US) {
    sendCommandResponse(command, true, ERR_COMMAND_NOT_FOUND);
    return;
  }

  // "us" sin parámetros: se responde con la relación de sensores disponibles
  if (command.firstParameter == PARAM_NONE) {
    sendCommandResponse(command, false, 0);
    sendSensorList();
    return;
  }

  Sensor *sensor = findSensor(command.sensorId);
  if (sensor == nullptr) {
    sendCommandResponse(command, true, ERR_UNKNOWN_SENSOR);
    return;
  }

  switch (command.firstParameter) {
    case PARAM_ONE_SHOT:
      // Si el sensor no responde se avisa ya, en lugar de confirmar y fallar después
      if (!checkSensorResponds(command, *sensor)) return;
      requestOneShot(*sensor);
      break;

    case PARAM_ON:
      // El periodo no puede ser menor que el retardo mínimo entre disparos
      if (command.value < sensor->minDelayMs) {
        sendCommandResponse(command, true, ERR_PERIOD_TOO_SHORT);
        return;
      }
      // Si el sensor no responde se avisa ya, en lugar de confirmar y fallar después
      if (!checkSensorResponds(command, *sensor)) return;
      // Con varios sensores periódicos a la vez, cada uno necesita un periodo mayor
      if (!periodIsAchievable(*sensor, command.value)) {
        sendCommandResponse(command, true, ERR_PERIOD_NOT_ACHIEVABLE);
        return;
      }
      startPeriodic(*sensor, command.value);
      break;

    case PARAM_OFF:
      stopPeriodic(*sensor);
      break;

    case PARAM_UNIT:
      sensor->unit = command.secondParameter;  // son 2 bits, cualquier valor es una unidad válida
      break;

    case PARAM_DELAY:
      // El SRF02 necesita SRF02_RANGING_TIME_MS para cada medida, no se admite un retardo menor
      if (command.value < SRF02_RANGING_TIME_MS) {
        sendCommandResponse(command, true, ERR_DELAY_TOO_SHORT);
        return;
      }
      // Con medidas periódicas activas, el nuevo retardo no puede superar al periodo
      if (sensor->periodic && command.value > sensor->periodMs) {
        sendCommandResponse(command, true, ERR_PERIOD_TOO_SHORT);
        return;
      }
      sensor->minDelayMs = command.value;
      break;

    case PARAM_STATUS:
      break;  // la respuesta se envía justo debajo

    default:
      sendCommandResponse(command, true, ERR_COMMAND_NOT_FOUND);
      return;
  }

  // Confirmación del comando; en one-shot la medida llega después, en su propia trama
  sendCommandResponse(command, false, 0);

  if (command.firstParameter == PARAM_STATUS) sendSensorStatus(*sensor);
}

// Comprueba si ha llegado un comando por CAN y, si es válido, lo ejecuta
void commandHandlerUpdate() {
  uint8_t data[8];
  uint8_t length;
  if (!canLinkReceive(data, length)) return;

  Command command;
  if (!decodeCommand(data, length, command)) return;

  executeCommand(command);
}