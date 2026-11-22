#include <Arduino.h>
#include "can_link.h"
#include "sensor_manager.h"
#include "command_handler.h"

// Inicializa el puerto serie, el bus CAN y los sensores
void setup() {
  Serial.begin(9600);
  while (!Serial);

  canLinkBegin();
  sensorManagerBegin();
}

// Atiende los comandos recibidos por CAN y gestiona las medidas de los sensores
void loop() {
  commandHandlerUpdate();
  sensorManagerUpdate();
}
