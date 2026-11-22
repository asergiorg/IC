#include "printer_manager.h"
#include "../shared/protocol.h"

void printHelpCommand(){
  Serial.println();
  Serial.println("Available commands:");
  Serial.println("  help - show this help message");
  Serial.println("  us <srf02> one-shot - produce one shot of the ultrasound sensor specified");
  Serial.println("  us <srf02> on <period_ms> - produce periodic shots of the ultrasound sensor specified (period cannot be lower than the minimum delay; with several sensors in periodic mode it must be at least 70 ms times the number of sensors)");
  Serial.println("  us <srf02> off - stops any periodic shot of the ultrasound sensor specified");
  Serial.println("  us <srf02> unit {inc | cm | ms | us} - change the unit of the measure a sensor return (ms and us are the echo time, in milliseconds and microseconds)");
  Serial.println("  us <srf02> delay <ms> - modify the minimun delay between consecutive shots of the srf02 sensor (at least 70 ms)");
  Serial.println("  us <srf02> status - return the status ");
  Serial.println("  us - show the relation between the available ultrasound sensors");
  Serial.println();
}

void printErrorMessage(int errorId){
  switch (errorId) {
  case ERR_COMMAND_NOT_FOUND:
      Serial.println("Command not found.");
      Serial.println("Type \"help\" to learn more about available commands.");
    break;
  case ERR_UNKNOWN_SENSOR: Serial.println("Sensor not found."); break;
  case ERR_I2C: Serial.println("I2C communication error (the sensor does not respond: check its connection, power supply and address)."); break;
  case ERR_DELAY_TOO_SHORT: Serial.println("Delay too short: the SRF02 needs at least 70 ms between shots."); break;
  case ERR_PERIOD_TOO_SHORT: Serial.println("Period too short: it cannot be lower than the minimum delay."); break;
  case ERR_PERIOD_NOT_ACHIEVABLE: Serial.println("Period not achievable: only one sensor can measure at a time and each measurement takes 70 ms, so with several sensors in periodic mode the period of all of them must be at least 70 ms times the number of sensors."); break;
  case ERROR_INVALID_SENSOR: Serial.println("Invalid sensor (it must be a number between 0 and 255)."); break;
  case ERROR_INVALID_VALUE:  Serial.println("Invalid value (it must be a number between 0 and 255)."); break;
  case ERROR_INVALID_UNIT:   Serial.println("Invalid unit (use inc, cm, ms or us)."); break;
  
  default:
    break;
  }
}