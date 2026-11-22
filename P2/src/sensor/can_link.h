#ifndef CAN_LINK_H
#define CAN_LINK_H

#include <Arduino.h>

void canLinkBegin();
bool canLinkReceive(uint8_t data[], uint8_t &length);
void canLinkSend(const uint8_t data[], uint8_t length);

#endif