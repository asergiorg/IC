#include "token_classifyer.h"
#include "string_manipulation.h"
#include "../shared/protocol.h"

uint8_t getFirstParameterValue(const String &token) {
    if (token == "one-shot") return PARAM_ONE_SHOT;
    if (token == "on")       return PARAM_ON;
    if (token == "off")      return PARAM_OFF;
    if (token == "unit")     return PARAM_UNIT;
    if (token == "delay")    return PARAM_DELAY;
    if (token == "status")   return PARAM_STATUS;
    return PARAM_NONE;
}

uint8_t getSecondParameterValue(const String &token) {
    if (token == "us")  return UNIT_US;
    if (token == "inc") return UNIT_INC;
    if (token == "cm")  return UNIT_CM;
    if (token == "ms")  return UNIT_MS;
    return UNIT_US;
}

String getFirstParameter(uint8_t code) {
    switch (code) {
        case PARAM_ON:       return "on";
        case PARAM_DELAY:    return "delay";
        case PARAM_UNIT:     return "unit";
        case PARAM_ONE_SHOT: return "one-shot";
        case PARAM_STATUS:   return "status";
        case PARAM_OFF:      return "off";
        default:             return "";
    }
}

String getSecondParameter(uint8_t code) {
    switch (code) {
        case UNIT_US:  return "us";
        case UNIT_INC: return "inc";
        case UNIT_CM:  return "cm";
        case UNIT_MS:  return "ms";
        default:       return "";
    }
}