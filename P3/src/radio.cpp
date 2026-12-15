#include "radio.h"
#include "settings.h"
#include "pmic.h"
#include <SPI.h>
#include <LoRa.h>

static uint8_t localAddress = BROADCAST_ADDRESS;

static volatile bool transmitting = false;  // Hay una transmisión en curso
static volatile bool txDoneFlag   = true;   // La radio ha avisado del fin de la transmisión
static uint32_t txBeginMs = 0;

// Buffer de un solo paquete que rellena el callback de recepción y vacía
// el bucle principal. Mientras está lleno, los paquetes nuevos se descartan
static volatile bool packetReady = false;
static RawPacket_t rxPacket;

// Callbacks de la librería LoRa. Se ejecutan dentro de la interrupción de
// DIO0, así que solo copian datos y activan flags: el procesado y los
// mensajes por el puerto serie se hacen en loop()
static void onReceive(int packetSize) {
  // Mientras se transmite no puede llegar un paquete válido: si salta la
  // interrupción es que la transmisión ha terminado
  if (transmitting) {
    txDoneFlag = true;
    return;
  }

  if (packetReady || packetSize < RADIO_HEADER_LENGTH) return;

  rxPacket.recipient = LoRa.read();
  rxPacket.sender    = LoRa.read();
  // Se leen por separado para fijar el orden: MSB primero
  uint8_t idHigh = LoRa.read();
  uint8_t idLow  = LoRa.read();
  rxPacket.msgId = ((uint16_t)idHigh << 8) | idLow;
  rxPacket.declaredLength = LoRa.read();

  rxPacket.length = 0;
  while (LoRa.available() && rxPacket.length < RADIO_MAX_PAYLOAD) {
    rxPacket.payload[rxPacket.length++] = LoRa.read();
  }

  rxPacket.rssi = LoRa.packetRssi();
  rxPacket.snr  = LoRa.packetSnr();
  packetReady = true;
}

static void onTxDone() {
  txDoneFlag = true;
}

bool radioBegin(uint8_t address, const LoRaConfig_t &config) {
  localAddress = address;

  if (!initPMIC()) {
    Serial.println("Initialization of BQ24195L failed!");
  } else {
    Serial.println("Initialization of BQ24195L succeeded!");
  }

  if (!LoRa.begin(LORA_FREQUENCY_HZ)) {
    Serial.println("LoRa init failed. Check your connections.");
    return false;
  }

  LoRa.setSyncWord(LORA_SYNC_WORD);
  LoRa.setPreambleLength(LORA_PREAMBLE_LENGTH);
  if (LORA_CRC_ENABLED) LoRa.enableCrc();

  radioApplyConfig(config);

  LoRa.onReceive(onReceive);
  LoRa.onTxDone(onTxDone);
  LoRa.receive();  // A partir de aquí la recepción está activa
  return true;
}

void radioApplyConfig(const LoRaConfig_t &config) {
  LoRa.idle();
  LoRa.setSignalBandwidth(long(BANDWIDTH_HZ[config.bandwidth_index]));
  LoRa.setSpreadingFactor(config.spreadingFactor);
  LoRa.setCodingRate4(config.codingRate);
  LoRa.setTxPower(config.txPower, PA_OUTPUT_PA_BOOST_PIN);
  LoRa.receive();
}

void radioSend(uint8_t destination, uint16_t msgId, const uint8_t *payload, uint8_t length) {
  while (!LoRa.beginPacket()) {
    delay(10);
  }
  LoRa.write(destination);
  LoRa.write(localAddress);
  LoRa.write((uint8_t)(msgId >> 8));
  LoRa.write((uint8_t)(msgId & 0xFF));
  LoRa.write(length);
  LoRa.write(payload, (size_t)length);

  // Los flags se preparan antes de arrancar la transmisión, porque el
  // callback de fin puede saltar en cualquier momento a partir de ahí
  txDoneFlag   = false;
  transmitting = true;
  txBeginMs    = millis();
  LoRa.endPacket(true);  // Asíncrono: el fin lo avisa onTxDone()
}

bool radioIsTransmitting() {
  return transmitting;
}

bool radioPollTxDone(uint32_t &txTimeMs) {
  if (!transmitting || !txDoneFlag) return false;

  txTimeMs = millis() - txBeginMs;
  transmitting = false;
  // La recepción se desactiva durante la transmisión: hay que reactivarla
  LoRa.receive();
  return true;
}

uint32_t radioLastTxBeginMs() {
  return txBeginMs;
}

bool radioReceive(RawPacket_t &packet) {
  if (!packetReady) return false;

  noInterrupts();
  packet = rxPacket;
  packetReady = false;
  interrupts();
  return true;
}

void printBinaryPayload(const uint8_t *payload, uint8_t length) {
  for (uint8_t i = 0; i < length; i++) {
    Serial.print((payload[i] & 0xF0) >> 4, HEX);
    Serial.print(payload[i] & 0x0F, HEX);
    Serial.print(" ");
  }
}
