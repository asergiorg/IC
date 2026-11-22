#include "can_link.h"
#include "../shared/protocol.h"
#include <CAN.h>

// Inicia el bus CAN a 500 kbps; si falla, se detiene el programa
void canLinkBegin() {
  if (!CAN.begin(500E3)) {
    Serial.println("Error starting CAN");
    while (1);
  }
}

// Comprueba si ha llegado un paquete del supervisor y copia sus bytes en data.
// Se consulta por polling para no mezclar accesos SPI del ISR con los del envío.
bool canLinkReceive(uint8_t data[], uint8_t &length) {
  int packetSize = CAN.parsePacket();
  if (packetSize == 0) return false;

  // Solo interesan los paquetes estándar con el ID de comandos
  if (CAN.packetExtended() || CAN.packetId() != (long)COMMAND_CAN_ID) return false;

  length = 0;
  while (CAN.available() && length < 8) {
    data[length++] = (uint8_t)CAN.read();
  }
  return true;
}

// Envía al supervisor un paquete CAN con los bytes indicados
void canLinkSend(const uint8_t data[], uint8_t length) {
  for (uint8_t i = 0; i < length; i++) {
  }
  Serial.println();
  CAN.beginPacket(RESPONSE_CAN_ID);
  CAN.write(data, length);
  CAN.endPacket();
}