#ifndef RADIO_H
#define RADIO_H

#include <Arduino.h>
#include "lora_config.h"

// La capa de radio envía y recibe bytes sin interpretarlos: no hay
// cabecera de aplicación. La longitud la transmite la cabecera explícita
// de LoRa (salvo con SF 6, que usa cabecera implícita de PACKET_LENGTH) y la separación entre redes la hace la sync word
const uint8_t RADIO_MAX_PACKET = 16;

// Paquete tal como llega por radio, junto con la calidad con que se recibió
typedef struct {
  uint8_t length;  // Bytes recibidos (hasta RADIO_MAX_PACKET)
  uint8_t data[RADIO_MAX_PACKET];
  int     rssi;    // dBm
  float   snr;     // dB
} RawPacket_t;

// Inicia el PMIC y la radio con la configuración indicada y deja la
// recepción activada. Devuelve false si la radio no responde
bool radioBegin(const LoRaConfig_t &config);

// Cambia los parámetros de la radio. No llamarla mientras se transmite
void radioApplyConfig(const LoRaConfig_t &config);

// Envía un paquete sin esperar a que acabe la transmisión
void radioSend(const uint8_t *data, uint8_t length);

bool radioIsTransmitting();

// Devuelve true una sola vez al acabar cada transmisión, con su duración
// medida, y reactiva la recepción
bool radioPollTxDone(uint32_t &txTimeMs);

// Instante (millis) en que empezó la última transmisión
uint32_t radioLastTxBeginMs();

// Copia en packet el último paquete recibido, si lo hay
bool radioReceive(RawPacket_t &packet);

void printBinaryPayload(const uint8_t *payload, uint8_t length);

#endif
