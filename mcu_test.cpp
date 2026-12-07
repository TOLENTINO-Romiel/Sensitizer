#include <cassert>
#include <cstdio>
#include "stubs/Wire.h"
#include "stubs/VL53L0X.h"
#include "stubs/SparkFun_Qwiic_Scale_NAU7802_Arduino_Library.h"
#define VL53L0X_h
#define SparkFun_Qwiic_Scale_NAU7802_Arduino_Library_h
#include "../ProMiniComplete/ProMiniComplete.ino"
void drain(){uint8_t b[40];while(Journal::oldest(b))Journal::ack(Journal::get(b+1));}
void fresh(){for(int i=0;i<6;i++){testClock+=250;tof.reading=400;sensors();automatic();}assert(validity()==3);}
void cmd(uint32_t n,char c){snprintf(input,sizeof(input),"C,%lu,%c",(unsigned long)n,c);command();}
int main(){
 setup();fresh();drain();outputs();assert(rgb==2);
 uint32_t seq=eventSeq;assert(logEvent(2));assert(Journal::count()==1);uint8_t b[40];assert(Journal::oldest(b)&&Journal::get(b+1)==seq+1);assert(Journal::healthy());
 // Restart preserves events; only matching ACK removes them.
 Journal::ack(seq);assert(Journal::count()==1);Journal::ack(seq+1);assert(Journal::count()==0);
 cmd(1,'M');assert(mode==MAINTENANCE&&rgb==1);drain();fresh();
 for(int i=0;i<6;i++){testClock+=250;tof.reading=70;sensors();automatic();}assert(!control.pump);
 cmd(3,'D');assert(control.pump);assert(Journal::count()==1); // accepted event written before actuation
 testClock=control.started+800;loop();assert(!control.pump);
 for(int i=0;i<7;i++){testClock+=250;sensors();}loop();assert(control.state==2);assert(Journal::count()>=2);drain();
 testClock+=4000;fresh();cmd(5,'B');assert(digitalRead(8)==HIGH);testClock+=301;outputs();assert(digitalRead(8)==LOW);
 cmd(7,'S');assert(mode==SLEEP&&rgb==4);testPins[2]=HIGH;
 sleepHook=[](){assert(rgb==4);assert(testPins[A3]==LOW);assert(!(ADCSRA&_BV(ADEN)));};sleepNow();assert(mode==AUTO&&rgb==2&&ADCSRA==128);drain();fresh();
 // Reserve a final slot for an in-flight command, rather than lose its result.
 control.state=1;control.pump=false;for(int i=0;i<23;i++)assert(logEvent(2));assert(!logEvent(2));assert(logEvent(6));assert(Journal::count()==24);drain();control.state=2;
 testClock+=4000;fresh();for(int i=0;i<21;i++)assert(logEvent(2));cmd(9,'D');assert(!control.pump);drain();
 testPins[10]=HIGH;cmd(11,'D');assert(!control.pump);testPins[10]=LOW;
 assert(logEvent(2));assert(Journal::oldest(b));for(int slot=0;slot<24;slot++)if(Journal::read(slot,b)){EEPROM.bytes[64+slot*40+13]^=1;break;}
 assert(!Journal::healthy());cmd(13,'D');assert(!control.pump&&!storageOK);
}
