#ifndef CAN_COMMUNICATIONS_H
#define CAN_COMMUNICATIONS_H

#include <Arduino.h>
#include <CAN.h>
#include "../shared/protocol.h"

void canBegin();
void send(const Command &command);

#endif