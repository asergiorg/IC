#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <Arduino.h>
#include "lora_config.h"
#include "radio.h"

// ---------------------------------------------------------------------
// Protocolo de coordinación entre el maestro y el esclavo.
// Todos los paquetes miden 6 bytes (48 bits), sin cabecera aparte. Del
// bit más al menos significativo, con el byte 0 primero:
//   Id de la pareja  :  8 bits (PAIR_ID, igual en maestro y esclavo)
//   tipo de mensaje  :  3 bits
//   Id del mensaje   :  8 bits
//   configuración    : 14 bits (ver configPack)
//   RSSI del otro    :  7 bits (-dBm, de 0 a -127 dBm, resolución 1 dB)
//   SNR del otro     :  8 bits (4 * dB con signo, resolución 0.25 dB)
// No hay direcciones: el tipo indica el sentido del mensaje y la sync
// word separa esta red de las demás. Los paquetes con otro Id de pareja
// se descartan al decodificarlos.
// La respuesta del esclavo lleva el mismo Id que el mensaje al que responde.
// ---------------------------------------------------------------------

const uint8_t MSG_PROBE       = 0x01;  // Maestro -> esclavo: sondeo del enlace
const uint8_t MSG_REPORT      = 0x02;  // Esclavo -> maestro: respuesta al sondeo
const uint8_t MSG_CONFIG_REQ  = 0x03;  // Maestro -> esclavo: propuesta de configuración
const uint8_t MSG_CONFIG_ACK  = 0x04;  // Esclavo -> maestro: configuración aceptada
const uint8_t MSG_CONFIG_NACK = 0x05;  // Esclavo -> maestro: configuración no válida

const uint8_t PACKET_LENGTH = 6;

typedef struct {
  uint8_t      type;
  uint8_t      msgId;
  LoRaConfig_t config;        // Actual (PROBE/REPORT) o propuesta (CONFIG_*)
  float        reportedRssi;  // Medidas del emisor sobre el último paquete recibido
  float        reportedSnr;
  int          rssi;          // Medidas locales de este paquete (solo al recibir)
  float        snr;
} Message_t;

void buildPacket(const Message_t &message, uint8_t packet[PACKET_LENGTH]);

// Comprueba el formato y el Id de pareja del paquete y lo decodifica
bool parseMessage(const RawPacket_t &packet, Message_t &message);

// PROBE y CONFIG_REQ los envía el maestro; el resto, el esclavo
bool sentByMaster(uint8_t type);

const char *messageTypeName(uint8_t type);
void printMessage(const char *prefix, const Message_t &message, bool received);

#endif
