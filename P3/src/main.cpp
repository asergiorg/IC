/* ---------------------------------------------------------------------
 *  Práctica 3 - Optimización de un enlace LoRa entre dos nodos
 *  Asignatura (GII-IoT)
 *
 *  Basado en el ejemplo MKR1310_LoRa_SendReceive_Binary. El nodo maestro
 *  ajusta de forma progresiva la configuración de las radios para
 *  minimizar el tiempo de transmisión, manteniendo el RSSI y el SNR por
 *  encima de unos umbrales. El nodo esclavo responde a sus sondeos y
 *  aplica los cambios que este le notifica.
 *
 *  El nodo se elige al compilar con el entorno de PlatformIO:
 *    pio run -e master -t upload
 *    pio run -e slave  -t upload
 *
 *  Requiere la versión modificada de la librería Arduino LoRa (CV de la
 *  asignatura) y la librería Arduino_BQ24195.
 * ---------------------------------------------------------------------
 */

#include <Arduino.h>
#include "settings.h"
#include "master_node.h"
#include "slave_node.h"

#if defined(NODE_MASTER) && defined(NODE_SLAVE)
  #error "Define only one node role: NODE_MASTER or NODE_SLAVE"
#elif defined(NODE_MASTER)
  static void (*const nodeBegin)()  = masterBegin;
  static void (*const nodeUpdate)() = masterUpdate;
#elif defined(NODE_SLAVE)
  static void (*const nodeBegin)()  = slaveBegin;
  static void (*const nodeUpdate)() = slaveUpdate;
#else
  #error "Node role not defined: build with 'pio run -e master' or 'pio run -e slave'"
#endif

void setup() {
  Serial.begin(115200);
  uint32_t start = millis();
  while (!Serial && millis() - start < SERIAL_WAIT_MS);

  nodeBegin();
}

void loop() {
  nodeUpdate();
}
