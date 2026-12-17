#ifndef SETTINGS_H
#define SETTINGS_H

#include <Arduino.h>
#include "lora_config.h"

// ---------------------------------------------------------------------
// Parámetros comunes a los dos nodos. Ambos deben compilarse con los
// mismos valores para que puedan entenderse.
// ---------------------------------------------------------------------

// Parámetros de la radio que no se optimizan
const long    LORA_FREQUENCY_HZ    = 868E6;
// Sync word propia: la radio descarta por hardware los paquetes de otras
// redes, lo que sustituye a las direcciones de la cabecera. Debe ser
// distinta para cada equipo; se evitan 0x12 (valor por defecto de la
// librería) y 0x34 (LoRaWAN público)
const uint8_t LORA_SYNC_WORD       = 0xB5;
// Identificador de la pareja maestro-esclavo. Va en todos los paquetes y
// cada nodo descarta los que llevan otro, de modo que un nodo ajeno que
// comparta la sync word no puede sondear ni reconfigurar al esclavo, ni
// suplantar sus respuestas. Debe ser distinto para cada pareja
const uint8_t PAIR_ID              = 0x5A;
const long    LORA_PREAMBLE_LENGTH = 8;     // Símbolos de preámbulo
const bool    LORA_CRC_ENABLED     = true;  // Descarta en la radio los paquetes corruptos

// Configuración de arranque y de emergencia: la usan ambos nodos al
// iniciarse y vuelven a ella si pierden el enlace
// BW 62.5 kHz, SF 10, CR 4/5, 2 dBm
const LoRaConfig_t SAFE_CONFIG = {6, 10, 5, 2};

// Umbrales mínimos de calidad del enlace. Se exigen en los dos sentidos
// (lo que mide el maestro y lo que le informa el esclavo)
const float RSSI_THRESHOLD_DBM = -90.0f;
const float SNR_THRESHOLD_DB   = 0.0f;

// Potencia de transmisión. El optimizador la sube para reforzar un enlace
// débil y la baja cuando sobra margen
const uint8_t TXPOWER_LIMIT_DBM    = 14;    // ETSI: 25 mW ERP en 868.0-868.6 MHz
const uint8_t POWER_STEP_DB        = 3;     // Paso al subir o bajar la potencia
// Tras bajar POWER_STEP_DB, RSSI y SNR deben quedar al menos este margen
// por encima de los umbrales; si no, no se baja
const float   POWER_DOWN_MARGIN_DB = 2.0f;

// Al reforzar el enlace no se pasa de este tiempo en el aire. Con el 1 %
// de duty cycle, 2 s de ToA suponen 200 s entre mensajes
const float REINFORCE_MAX_TOA_MS = 2000.0f;

// Duty cycle del 1 %: tras transmitir durante T, esperar 100 * T
const uint32_t DUTY_CYCLE_FACTOR  = 100;
const uint32_t MIN_TX_INTERVAL_MS = 3000;  // Separación mínima entre envíos

// Tolerancia a fallos
const uint32_t REPLY_MARGIN_MS    = 500;  // Margen sobre el tiempo de ida y vuelta de un mensaje
const uint8_t  MAX_ATTEMPTS       = 3;    // Intentos para contactar con una configuración nueva
const uint8_t  LINK_LOST_ATTEMPTS = 6;    // Fallos seguidos para dar el enlace por perdido
const uint8_t  VALIDATION_PROBES  = 3;    // Sondeos buenos seguidos antes de dar por buena una configuración

// Tiempo máximo esperando a que se abra el monitor serie, para que los
// nodos también funcionen alimentados con batería
const uint32_t SERIAL_WAIT_MS = 5000;

#endif
