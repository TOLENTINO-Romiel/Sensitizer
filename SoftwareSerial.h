#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define A0 14
#define A1 15
#define A2 16
#define A3 17
#define F(x) x
inline uint32_t testClock=2000;
inline int testPins[32]={};
inline uint32_t millis(){return testClock;}
inline void digitalWrite(int p,int v){testPins[p]=v;}
inline void pinMode(int,int){}
inline int digitalRead(int p){return testPins[p];}
struct TestSerial {
 void begin(int){} void flush(){} void println(){} void stopListening(){} void listen(){} int available(){return 0;} char read(){return 0;}
 template<class T> void print(T){} template<class T> void println(T){}
};
inline TestSerial Serial;
struct SoftwareSerial: TestSerial {SoftwareSerial(int,int){}};

inline void delay(uint32_t t){testClock+=t;}
#define A4 18
#define A5 19
#define INPUT 0
inline int digitalPinToInterrupt(int p){return p;}
inline void attachInterrupt(int,void(*)(),int){}
inline void detachInterrupt(int){}
inline void cli(){}
inline void sei(){}
