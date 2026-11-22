#ifndef PRINTER_MANAGER_H
#define PRINTER_MANAGER_H

#include <Arduino.h>

// Errores que detecta el propio supervisor antes de enviar el comando.
// Los del sensor (0-6) están en protocol.h; estos empiezan en 100 para no coincidir con ellos.
#define ERROR_INVALID_SENSOR    100
#define ERROR_INVALID_VALUE     101
#define ERROR_INVALID_UNIT      102

void printHelpCommand();
void printErrorMessage(int errorId);

#endif