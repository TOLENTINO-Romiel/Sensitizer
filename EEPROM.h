#pragma once
#include <stdint.h>
#include <string.h>
struct TestEEPROM {
 uint8_t bytes[1024];bool fail=false;
 TestEEPROM(){memset(bytes,255,sizeof(bytes));}
 uint8_t read(int address){return bytes[address];}
 void update(int address,uint8_t value){if(!fail)bytes[address]=value;}
};
inline TestEEPROM EEPROM;
