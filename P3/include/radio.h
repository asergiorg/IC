#ifndef RADIO_H
#define RADIO_H

#include <Arduino.h>
#include "lora_config.h"

// Cabecera de cada paquete: destinatario, remitente, Id del mensaje
// (2 bytes, MSB primero) y longitud del payload
const uint8_t RADIO_HEADER_LENGTH = 5;
const uint8_t RADIO_MAX_PAYLOAD   = 16;

// Paquete tal como llega por radio, junto con la calidad con que se recibió
typedef struct {
  uint8_t  recipient;
  uint8_t  sender;
  uint16_t msgId;
  uint8_t  declaredLength;  // Longitud indicada en la cabecera
  uint8_t  length;          // Bytes de payload leídos realmente
  uint8_t  payload[RADIO_MAX_PAYLOAD];
  int      rssi;            // dBm
  float    snr;             // dB
} RawPacket_t;

// Inicia el PMIC y la radio con la configuración indicada y deja la
// recepción activada. Devuelve false si la radio no responde
bool radioBegin(uint8_t localAddress, const LoRaConfig_t &config);

// Cambia los parámetros de la radio. No llamarla mientras se transmite
void radioApplyConfig(const LoRaConfig_t &config);

// Envía un paquete sin esperar a que acabe la transmisión
void radioSend(uint8_t destination, uint16_t msgId, const uint8_t *payload, uint8_t length);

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
