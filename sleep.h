#pragma once
#define _BV(x) (1<<(x))
#define ADEN 7
#define INTF0 0
#define SLEEP_MODE_PWR_DOWN 2
inline uint8_t ADCSRA=128,EIFR=0;
inline void (*sleepHook)()=nullptr;
inline void set_sleep_mode(int){}
inline void sleep_enable(){}
inline void sleep_disable(){}
inline void sleep_bod_disable(){}
inline void sleep_cpu(){if(sleepHook)sleepHook();}
