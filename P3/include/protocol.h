#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <Arduino.h>
#include "lora_config.h"
#include "radio.h"

// ---------------------------------------------------------------------
// Protocolo de coordinación entre el maestro y el esclavo.
// Todos los mensajes tienen el mismo payload de 5 bytes:
//   byte 0   : tipo de mensaje
//   bytes 1-2: configuración de radio (ver configPack)
//   byte 3   : RSSI del último paquete recibido del otro nodo (-2 * dBm)
//   byte 4   : SNR del último paquete recibido del otro nodo (4 * dB, con signo)
// La respuesta del esclavo lleva el mismo Id que el mensaje al que responde.
// ---------------------------------------------------------------------

const uint8_t MSG_PROBE       = 0x01;  // Maestro -> esclavo: sondeo del enlace
const uint8_t MSG_REPORT      = 0x02;  // Esclavo -> maestro: respuesta al sondeo
const uint8_t MSG_CONFIG_REQ  = 0x03;  // Maestro -> esclavo: propuesta de configuración
const uint8_t MSG_CONFIG_ACK  = 0x04;  // Esclavo -> maestro: configuración aceptada
const uint8_t MSG_CONFIG_NACK = 0x05;  // Esclavo -> maestro: configuración no válida

const uint8_t PAYLOAD_LENGTH = 5;
const uint8_t PACKET_LENGTH  = RADIO_HEADER_LENGTH + PAYLOAD_LENGTH;

typedef struct {
  uint8_t      type;
  uint16_t     msgId;
  LoRaConfig_t config;        // Actual (PROBE/REPORT) o propuesta (CONFIG_*)
  float        reportedRssi;  // Medidas del emisor sobre el último paquete recibido
  float        reportedSnr;
  int          rssi;          // Medidas locales de este paquete (solo al recibir)
  float        snr;
} Message_t;

void buildPayload(const Message_t &message, uint8_t payload[PAYLOAD_LENGTH]);

// Comprueba el formato del payload y lo decodifica
bool parseMessage(const RawPacket_t &packet, Message_t &message);

// El paquete va dirigido a este nodo y lo envía el nodo esperado
bool packetIsFrom(const RawPacket_t &packet, uint8_t localAddress, uint8_t expectedSender);

const char *messageTypeName(uint8_t type);
void printMessage(const char *prefix, const Message_t &message, bool received);

#endif
