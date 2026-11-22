#ifndef SENSOR_MANAGER_H
#define SENSOR_MANAGER_H

#include <Arduino.h>

#define NUM_SENSORS 2

struct Sensor {
  // Configuración
  uint8_t id;
  uint8_t i2cAddress;      // dirección de 7 bits
  uint8_t unit;
  uint8_t minDelayMs;
  uint8_t periodMs;
  bool    periodic;

  // Estado de las medidas
  bool     oneShotPending;
  bool     ranging;
  uint8_t  rangingUnit;
  uint8_t  rangingFrameType;
  uint32_t rangingStartMs;
  uint32_t lastShotMs;
  uint32_t lastPeriodicMs;
};

void sensorManagerBegin();
void sensorManagerUpdate();

Sensor *findSensor(uint8_t id);
void requestOneShot(Sensor &sensor);
void startPeriodic(Sensor &sensor, uint8_t periodMs);
void stopPeriodic(Sensor &sensor);
bool periodIsAchievable(const Sensor &sensor, uint8_t periodMs);

void sendSensorStatus(const Sensor &sensor);
void sendSensorList();

#endif