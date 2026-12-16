#ifndef LORA_CONFIG_H
#define LORA_CONFIG_H

#include <Arduino.h>

// Configuración de la radio que se negocia entre los nodos
typedef struct {
  uint8_t bandwidth_index;  // Índice en BANDWIDTH_HZ [0, 9]
  uint8_t spreadingFactor;  // [6, 12]
  uint8_t codingRate;       // Denominador de la tasa 4/x [5, 8]
  uint8_t txPower;          // [2, 20] dBm
} LoRaConfig_t;

// Rangos válidos. SF 6 exige el modo de cabecera implícita (ver tabla 12
// del manual del SEMTECH SX1276): ver usesImplicitHeader
const uint8_t BW_INDEX_MAX = 9;
const uint8_t SF_MIN       = 6;
const uint8_t SF_MAX       = 12;
const uint8_t CR_MIN       = 5;
const uint8_t CR_MAX       = 8;
const uint8_t TXPOWER_MIN  = 2;
const uint8_t TXPOWER_MAX  = 20;

// Anchos de banda disponibles en Hz. Duplicar el ancho de banda divide
// a la mitad el tiempo de transmisión
extern const double BANDWIDTH_HZ[BW_INDEX_MAX + 1];

bool configIsValid(const LoRaConfig_t &config);
bool configEquals(const LoRaConfig_t &a, const LoRaConfig_t &b);

// SF 6 solo funciona con cabecera implícita: la longitud, el CR y el CRC
// no viajan en el paquete y ambos nodos deben conocerlos de antemano
bool usesImplicitHeader(const LoRaConfig_t &config);

// Empaquetado en 14 bits, del más al menos significativo:
//   BW (4) | SF - 6 (3) | CR - 5 (2) | TxPower - 2 (5)
// Al desempaquetar pueden salir valores fuera de rango: comprobarlos con
// configIsValid
const uint8_t CONFIG_BITS = 14;
uint16_t configPack(const LoRaConfig_t &config);
LoRaConfig_t configUnpack(uint16_t bits);

// Tiempo en el aire teórico de un paquete de packetLength bytes
// (fórmula de la sección 4.1.1.6 del manual del SX1276)
float timeOnAirMs(const LoRaConfig_t &config, uint8_t packetLength);

void printConfig(const LoRaConfig_t &config);

#endif
