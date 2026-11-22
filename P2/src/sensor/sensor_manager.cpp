#include "sensor_manager.h"
#include "../shared/protocol.h"
#include "srf02.h"
#include "message_codec.h"
#include <Wire.h>

// Relación entre identificador de sensor y dirección I2C (7 bits).
// 0x70 es la de fábrica (0xE0 en formato de 8 bits); el segundo sensor debe estar reconfigurado a 0x71 (0xE2).
static const uint8_t SENSOR_IDS[NUM_SENSORS]       = {1, 2};
static const uint8_t SENSOR_ADDRESSES[NUM_SENSORS] = {0x70, 0x71};

static const uint8_t DEFAULT_MIN_DELAY_MS = SRF02_RANGING_TIME_MS;

static Sensor sensors[NUM_SENSORS];

// Inicia el bus I2C, deja los sensores con su configuración por defecto
// y muestra por el puerto serie si cada uno responde
void sensorManagerBegin() {
  Wire.begin();
  delay(SRF02_INIT_DELAY_MS);

  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    Sensor &s = sensors[i];
    s.id               = SENSOR_IDS[i];
    s.i2cAddress       = SENSOR_ADDRESSES[i];
    s.unit             = UNIT_CM;
    s.minDelayMs       = DEFAULT_MIN_DELAY_MS;
    s.periodMs         = 0;
    s.periodic         = false;
    s.oneShotPending   = false;
    s.ranging          = false;
    s.rangingUnit      = UNIT_CM;
    s.rangingFrameType = FRAME_ONE_SHOT;
    s.rangingStartMs   = 0;
    s.lastShotMs       = 0;
    s.lastPeriodicMs   = 0;

    Serial.print("SRF02 sensor ");
    Serial.print(s.id);
    Serial.print(" at 0x");
    Serial.print(s.i2cAddress, HEX);
    Serial.println(srf02IsPresent(s.i2cAddress) ? ": detected" : ": NOT detected");
  }
}

// Busca un sensor por su identificador; devuelve nullptr si no existe
Sensor *findSensor(uint8_t id) {
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    if (sensors[i].id == id) return &sensors[i];
  }
  return nullptr;
}

// Marca una medida puntual pendiente; se lanzará en cuanto el sensor pueda
void requestOneShot(Sensor &sensor) {
  sensor.oneShotPending = true;
}

// Activa las medidas periódicas con el periodo indicado
void startPeriodic(Sensor &sensor, uint8_t periodMs) {
  sensor.periodic = true;
  sensor.periodMs = periodMs;
  // Se deja el instante anterior un periodo atrás para que el primer disparo salga sin esperar
  sensor.lastPeriodicMs = millis() - periodMs;
}

// Desactiva las medidas periódicas
void stopPeriodic(Sensor &sensor) {
  sensor.periodic = false;
}

// Comprueba si el sensor puede medir con ese periodo sin que otros sensores en modo periódico
// lo retrasen. Como solo mide un sensor cada vez y cada medida tarda SRF02_RANGING_TIME_MS,
// el periodo de todos los sensores periódicos (incluido este) debe ser al menos
// SRF02_RANGING_TIME_MS por el número de sensores periódicos.
bool periodIsAchievable(const Sensor &sensor, uint8_t periodMs) {
  uint8_t activeSensors = 1;       // este sensor
  uint8_t shortestPeriod = periodMs;

  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    if (&sensors[i] == &sensor || !sensors[i].periodic) continue;
    activeSensors++;
    if (sensors[i].periodMs < shortestPeriod) shortestPeriod = sensors[i].periodMs;
  }

  return shortestPeriod >= SRF02_RANGING_TIME_MS * activeSensors;
}

// Avisa al supervisor de un fallo de I2C. Si era una medida periódica se detiene
// para no repetir el mismo error en cada periodo.
static void reportI2cError(Sensor &sensor, uint8_t frameType) {
  Command echo;
  echo.operation       = OP_US;
  echo.sensorId        = sensor.id;
  echo.firstParameter  = (frameType == FRAME_ONE_SHOT) ? PARAM_ONE_SHOT : PARAM_ON;
  echo.secondParameter = 0;
  echo.value           = 0;
  sendCommandResponse(echo, true, ERR_I2C);

  if (frameType == FRAME_PERIODIC) sensor.periodic = false;
}

// Indica si algún sensor está en mitad de una medida
static bool anySensorRanging() {
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    if (sensors[i].ranging) return true;
  }
  return false;
}

// Intenta lanzar una medida (puntual o periódica) si toca y se respeta el retardo mínimo
static void tryStartRanging(Sensor &sensor, uint32_t now) {
  bool periodicDue = sensor.periodic && (now - sensor.lastPeriodicMs >= sensor.periodMs);
  if (!sensor.oneShotPending && !periodicDue) return;
  if (now - sensor.lastShotMs < sensor.minDelayMs) return;

  // Dos SRF02 midiendo a la vez se interfieren, así que solo mide un sensor cada vez
  if (anySensorRanging()) return;

  // La medida puntual tiene prioridad; la periódica queda pendiente para el siguiente disparo
  uint8_t frameType = sensor.oneShotPending ? FRAME_ONE_SHOT : FRAME_PERIODIC;
  if (frameType == FRAME_ONE_SHOT) {
    sensor.oneShotPending = false;
  } else {
    sensor.lastPeriodicMs = now;
  }

  if (!srf02StartRanging(sensor.i2cAddress, sensor.unit)) {
    reportI2cError(sensor, frameType);
    return;
  }

  sensor.ranging          = true;
  sensor.rangingStartMs   = now;
  sensor.rangingUnit      = sensor.unit;
  sensor.rangingFrameType = frameType;
  sensor.lastShotMs       = now;
}

// Lee el resultado de una medida terminada y lo envía como una trama de un solo bloque
static void finishRanging(Sensor &sensor) {
  sensor.ranging = false;

  uint16_t distance;
  if (!srf02ReadRange(sensor.i2cAddress, distance)) {
    reportI2cError(sensor, sensor.rangingFrameType);
    return;
  }

  // El SRF02 solo da el tiempo en microsegundos; para la unidad ms se convierte aquí, redondeando
  if (sensor.rangingUnit == UNIT_MS) distance = (distance + 500) / 1000;

  sendFrameStart(sensor.rangingFrameType, 1);
  sendMeasurementBlock(sensor.id, sensor.rangingUnit, distance);
  sendFrameEnd(sensor.rangingFrameType, 1);
}

// Se llama en cada vuelta del loop: termina las medidas que ya han acabado y lanza las que toquen.
// La espera de la medida se hace con millis() para no bloquear.
void sensorManagerUpdate() {
  uint32_t now = millis();

  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    Sensor &s = sensors[i];
    if (s.ranging) {
      if (now - s.rangingStartMs >= SRF02_RANGING_TIME_MS) finishRanging(s);
    } else {
      tryStartRanging(s, now);
    }
  }
}

// Envía el bloque de status de un sensor
static void sendStatusOf(const Sensor &s) {
  sendStatusBlock(s.id, s.i2cAddress, s.minDelayMs, s.periodic, s.unit, s.periodMs);
}

// Envía una trama de status con un solo sensor
void sendSensorStatus(const Sensor &sensor) {
  sendFrameStart(FRAME_STATUS, 1);
  sendStatusOf(sensor);
  sendFrameEnd(FRAME_STATUS, 1);
}

// Envía la relación de sensores disponibles (los que responden en el bus I2C),
// con un bloque por sensor que indica su identificador y su dirección
void sendSensorList() {
  bool available[NUM_SENSORS];
  uint8_t count = 0;
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    available[i] = srf02IsPresent(sensors[i].i2cAddress);
    if (available[i]) count++;
  }

  sendFrameStart(FRAME_SENSORS, count);
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    if (available[i]) sendSensorListBlock(sensors[i].id, sensors[i].i2cAddress);
  }
  sendFrameEnd(FRAME_SENSORS, count);
}
