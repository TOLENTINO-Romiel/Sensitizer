#pragma once
#include "SoftwareSerial.h"
#include <math.h>
#define WIRE_HAS_TIMEOUT 1
struct TestWire {
 bool fail=false,shortRead=false;uint8_t reg=0,index=0;int32_t raw=363032;
 void begin(){}void end(){}void setClock(long){}void setWireTimeout(long,bool){}void clearWireTimeoutFlag(){}bool getWireTimeoutFlag(){return fail;}
 void beginTransmission(uint8_t){}void write(uint8_t v){reg=v;}
 uint8_t endTransmission(bool=true){return fail?2:0;}
 uint8_t requestFrom(uint8_t,uint8_t n){index=0;return shortRead?0:n;}
 uint8_t read(){if(reg==0)return 0x20;return (uint32_t(raw)>>(8*(2-index++)))&255;}
};
inline TestWire Wire;
