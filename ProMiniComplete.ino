/* Complete actual VL53L0X + NAU7802 + spill, bounded physical pump, verified HTTPS companion.
   NO synthetic distance/weight or software refill. D3 RX, D4 TX, D9 pump, D10 spill.
   A0/A1 sensor enables ON together; A3 spill ON. No deep sleep in this button version.
   EEPROM 0..63 stores command journal only, NEVER current sensor readings.
*/
#include <Wire.h>
#include <SoftwareSerial.h>
#include <EEPROM.h>
#include "src/ToF/VL53L0X.h"
#include "src/Scale/SparkFun_Qwiic_Scale_NAU7802_Arduino_Library.h"
#include "Config.h"
#include "Control.h"
#include "EventJournal.h"
#include <avr/sleep.h>
#include <avr/power.h>
// Requires the Wire.setWireTimeout API supplied by Arduino AVR Boards 1.8.6.
SoftwareSerial link(3,4);VL53L0X tof;NAU7802 nau;Control control;
enum Mode : uint8_t { SLEEP=0,AUTO=1,MAINTENANCE=2 };
Mode mode=AUTO;uint32_t eventSeq=0,dropped=0,eventSentAt=0,periodicAt=0,sleepAt=0,buzzUntil=0;
bool debugEnabled=DEBUG_DEFAULT,sleepPending=false,handPresent=false,spillPrevious=false;uint8_t priorValidity=255,rgb=0;
volatile bool wakeFlag=false;
bool tofReady=false,nauReady=false,storageOK=true,tofOK=false,weightOK=false;
int16_t distanceMM=-1;int32_t weightDG=0,rawWindow[5]={};
uint8_t rawCount=0,rawIndex=0;
uint32_t tofAt=0,weightAt=0,tofPoll=0,nauPoll=0,sentAt=0,retryAt=0,generation=0;
uint32_t observedTofAt=0,lastStart=0,debugAt=0;uint8_t nearCount=0,farCount=0;bool handArmed=false;
uint8_t activeSlot=1;char input[32];uint8_t used=0;bool overflowed=false;
bool wet(){return digitalRead(10)==(SPILL_WET_HIGH?HIGH:LOW);}
bool selectBus(uint8_t channel){
#if USE_TCA9548A
  Wire.beginTransmission(0x70);Wire.write(uint8_t(1U<<channel));return Wire.endTransmission()==0 && !Wire.getWireTimeoutFlag();
#else
  (void)channel;return true;
#endif
}
bool probe(uint8_t a){Wire.beginTransmission(a);return Wire.endTransmission()==0 && !Wire.getWireTimeoutFlag();}
bool readBytes(uint8_t address,uint8_t reg,uint8_t* out,uint8_t count){
  Wire.beginTransmission(address);Wire.write(reg);
  if(Wire.endTransmission(false)!=0)return false;
  if(Wire.requestFrom(address,count)!=count)return false;
  for(uint8_t i=0;i<count;i++)out[i]=Wire.read();
  return !Wire.getWireTimeoutFlag();
}
void initSensors(){
  tofOK=weightOK=false;rawCount=rawIndex=0;tofReady=nauReady=false;
  Wire.clearWireTimeoutFlag();
  if(selectBus(TOF_MUX_CHANNEL) && probe(0x29)){
    tof.setTimeout(100);tofReady=tof.init() && tof.setMeasurementTimingBudget(20000) && !Wire.getWireTimeoutFlag();
  }
  Wire.clearWireTimeoutFlag();
  if(selectBus(NAU_MUX_CHANNEL) && probe(0x2A))nauReady=nau.begin(Wire) && !Wire.getWireTimeoutFlag();
  Serial.print(F("ToF init="));Serial.print(tofReady);Serial.print(F(" NAU init="));Serial.println(nauReady);
  retryAt=millis();weightAt=millis();
}
uint8_t validity(){return (tofOK && millis()-tofAt<1200?1:0) | (weightOK && millis()-weightAt<1500?2:0);}
void sensors(){
  // Never execute blocking I2C operations while the physical output is ON.
  if(control.pump)return;
  if(control.state!=1 && (!tofReady || !nauReady) && millis()-retryAt>=5000)initSensors();
  if(tofReady && millis()-tofPoll>=200){
    tofPoll=millis();Wire.clearWireTimeoutFlag();
    if(!selectBus(TOF_MUX_CHANNEL) || !probe(0x29)){tofReady=tofOK=false;distanceMM=-1;}
    else{
      uint16_t d=tof.readRangeSingleMillimeters();
      if(tof.timeoutOccurred() || Wire.getWireTimeoutFlag() || tof.last_status || d==65535 || d==0){tofReady=tofOK=false;distanceMM=-1;}
      else{distanceMM=d>=8190?8190:d;tofOK=true;tofAt=millis();}
    }
  }
  if(nauReady && millis()-nauPoll>=50){
    nauPoll=millis();Wire.clearWireTimeoutFlag();uint8_t status=0,b[3];
    if(!selectBus(NAU_MUX_CHANNEL) || !readBytes(0x2A,0x00,&status,1)){nauReady=weightOK=false;rawCount=0;}
    else if(status & 0x20){ // NAU7802 PU_CTRL.CR: conversion ready
      if(!readBytes(0x2A,0x12,b,3)){nauReady=weightOK=false;rawCount=0;}
      else{
        int32_t raw=(uint32_t(b[0])<<16)|(uint32_t(b[1])<<8)|b[2];if(raw&0x800000)raw|=(int32_t)0xFF000000UL;
        if(raw<=-8388608L || raw>=8388607L){nauReady=weightOK=false;rawCount=0;}
        else{
          rawWindow[rawIndex]=raw;rawIndex=(rawIndex+1)%5;if(rawCount<5)rawCount++;
          int32_t sum=0;for(uint8_t i=0;i<rawCount;i++)sum+=rawWindow[i];
          float dg=(float(sum)/rawCount-ZERO_OFFSET)*10.0f/CALIBRATION_FACTOR;
          if(!isfinite(dg) || dg < -150000 || dg > 150000){nauReady=weightOK=false;}
          else{weightDG=lroundf(dg);weightAt=millis();weightOK=rawCount==5;}
        }
      }
    }
    else if(millis()-weightAt>2000){nauReady=weightOK=false;rawCount=0;}
  }
}
uint16_t crc(const uint8_t* b,uint8_t n){uint16_t v=0xFFFF;while(n--){v^=*b++;for(uint8_t i=0;i<8;i++)v=(v>>1)^((v&1)?0xA001:0);}return v;}
void put32(uint8_t* b,uint32_t v){for(uint8_t i=0;i<4;i++)b[i]=v>>(8*i);}
uint32_t get32(const uint8_t* b){uint32_t v=0;for(uint8_t i=0;i<4;i++)v|=uint32_t(b[i])<<(8*i);return v;}
bool loadSlot(uint8_t slot,uint8_t* b){for(uint8_t i=0;i<32;i++)b[i]=EEPROM.read(slot*32+i);return b[0]==0xA9 && b[1]==1 && b[31]==0xA5 && b[18]<=4 && b[19]<=1 && crc(b,28)==(uint16_t(b[28])|uint16_t(b[29])<<8);}
bool persist(){
  uint8_t b[32]={0xA9,1};put32(b+2,++generation);put32(b+6,control.id);put32(b+10,control.before);put32(b+14,control.after);b[18]=control.state;b[19]=control.afterValid;b[20]=mode;put32(b+21,eventSeq);
  uint16_t c=crc(b,28);b[28]=c;b[29]=c>>8;b[31]=0xA5;uint8_t slot=activeSlot^1;int base=slot*32;
  EEPROM.update(base+31,0);for(uint8_t i=0;i<31;i++)EEPROM.update(base+i,b[i]);EEPROM.update(base+31,b[31]);
  uint8_t check[32];if(!loadSlot(slot,check)||memcmp(b,check,32))return false;activeSlot=slot;return true;
}
bool logEvent(uint8_t type){
  if(Journal::count()>=Journal::SLOTS || (control.state==1 && type!=6 && Journal::count()>=23) || (control.pump && type!=6)){dropped++;return false;}
  if(eventSeq==0xFFFFFFFFUL){storageOK=false;return false;}
  ++eventSeq;if(!persist()){storageOK=false;return false;}
  uint8_t b[40]={};Journal::put(b+1,eventSeq);Journal::put(b+5,millis());Journal::put(b+9,control.id);
  Journal::put(b+13,weightDG);Journal::put(b+17,control.before);Journal::put(b+21,control.after);
  b[25]=distanceMM;b[26]=distanceMM>>8;b[27]=type;b[28]=mode;b[29]=mode==SLEEP?0:validity();b[30]=control.state;
  b[31]=wet();b[32]=control.pump;b[33]=control.afterValid;b[34]=rgb;b[35]=digitalRead(8);
  if(!Journal::write(b)){storageOK=false;return false;}return true;
}
void sendEvent(){
  uint8_t b[40];if(!Journal::oldest(b))return;
  // Byte-identical, CRC-protected record; ESP ACKs only after flash read-back.
  link.print(F("E,"));const char hex[]="0123456789ABCDEF";
  for(uint8_t i=0;i<40;i++){link.print(hex[b[i]>>4]);link.print(hex[b[i]&15]);}link.println();
}
void report(){
  link.print(F("V2,"));link.print(control.id);link.print(',');link.print(weightDG);link.print(',');link.print(control.state);
  link.print(',');link.print(distanceMM);link.print(',');link.print(control.pump?1:0);link.print(',');link.print(wet()?1:0);
  link.print(',');link.print(storageOK?1:0);link.print(',');link.print(mode==SLEEP?0:validity());link.print(',');link.print(control.before);
  link.print(',');link.print(control.after);link.print(',');link.print(control.afterValid?1:0);link.print(',');link.print(mode);
  link.print(',');link.print(Journal::count());link.print(',');link.print(dropped);link.print(',');link.print(rgb);
  link.print(',');link.print(digitalRead(8));link.print(',');link.println(debugEnabled?1:0);
}
void outputs(){
  // Distinct mode colors; red+green is yellow. GPIO states persist during power-down.
  rgb=mode==AUTO?2:mode==MAINTENANCE?(LED_HAS_BLUE?1:6):4;
  const uint8_t ledPins[3]={PIN_LED_R,PIN_LED_G,PIN_LED_B};
  for(uint8_t i=0;i<3;i++){bool on=(rgb>>(2-i))&1;if(i==2&&!LED_HAS_BLUE)on=false;digitalWrite(ledPins[i],on==bool(LED_ACTIVE_HIGH)?HIGH:LOW);}
  if(buzzUntil && int32_t(millis()-buzzUntil)>=0){digitalWrite(8,LOW);buzzUntil=0;}
}
void beep(uint16_t ms){digitalWrite(8,HIGH);buzzUntil=millis()+ms;}
void stopNow(){if(control.pump || control.state==1){digitalWrite(9,LOW);control.stop(millis(),true);control.state=4;storageOK=persist();logEvent(6);}}
void setMode(Mode m){
  stopNow();mode=m;handArmed=handPresent=false;nearCount=farCount=0;outputs();
  storageOK=persist();logEvent(9);sleepPending=m==SLEEP;sleepAt=millis();
}
void startDispense(uint32_t id){
  if(!Journal::healthy())storageOK=false;
  if(!storageOK || millis()<2000 || millis()-lastStart<3000)return;
  bool safe=mode!=SLEEP && validity()==3 && !wet() && weightDG>=MIN_LIQUID_DG && Journal::count()<=20;
  if(control.accept(id,millis(),weightDG,safe)){
    storageOK=persist();
    if(!storageOK){control.state=4;control.pump=false;}
    else if(control.state==1){
      if(wet() || validity()!=3){control.state=4;storageOK=persist();}
      else if(logEvent(5)){
        if(wet() || validity()!=3){control.state=4;storageOK=persist();logEvent(6);}
        else{control.started=millis();lastStart=millis();handArmed=false;nearCount=farCount=0;control.pump=true;digitalWrite(9,HIGH);}
      }else{control.state=4;storageOK=persist();}
    }
    Serial.print(F("Command "));Serial.print(id);Serial.print(F(" state="));Serial.println(control.state);
  }
  report();
}
void command(){
  if(!strncmp(input,"A,",2)){char* e;uint32_t n=strtoul(input+2,&e,10);if(!*e)Journal::ack(n);return;}
  if(strncmp(input,"C,",2))return;
  char* end;uint32_t id=strtoul(input+2,&end,10);
  if(end==input+2 || *end!=',' || !end[1] || end[2] || !(id&1) || id<=control.id)return;
  char action=end[1];
  if(action=='D'){startDispense(id);return;}
  if(!strchr("UMSWROBQ",action))return;
  if(action=='O')stopNow();else if(control.state==1)return;
  control.id=id;control.state=2;control.afterValid=false;
  if(action=='U')setMode(AUTO);
  if(action=='M')setMode(MAINTENANCE);
  if(action=='S')setMode(SLEEP);
  if(action=='W')setMode(AUTO);
  if(action=='R' && mode!=SLEEP){sensors();}
  if(action=='B'){if(mode==MAINTENANCE)beep(300);else control.state=3;}
  if(action=='Q')debugEnabled=!debugEnabled;
  storageOK=persist();logEvent(10);report();
}
void wakeISR(){detachInterrupt(digitalPinToInterrupt(2));wakeFlag=true;}
void sleepNow(){
  sleepPending=false;digitalWrite(9,LOW);digitalWrite(8,LOW);buzzUntil=0;outputs();report();Serial.flush();
  link.stopListening();Wire.end();digitalWrite(A4,LOW);digitalWrite(A5,LOW);
#if CUT_SENSOR_POWER_IN_SLEEP
  digitalWrite(A0,LOW);digitalWrite(A1,LOW);
#else
  // Power down NAU analog/digital core while retaining supplies and safe bus levels.
  Wire.begin();Wire.setWireTimeout(25000,true);nau.powerDown();Wire.end();digitalWrite(A4,LOW);digitalWrite(A5,LOW);
#endif
  digitalWrite(A3,LOW);pinMode(10,INPUT);digitalWrite(10,LOW);
  uint8_t savedADC=ADCSRA;ADCSRA&=~_BV(ADEN);wakeFlag=false;set_sleep_mode(SLEEP_MODE_PWR_DOWN);
  cli();EIFR=_BV(INTF0);attachInterrupt(digitalPinToInterrupt(2),wakeISR,LOW);
  if(digitalRead(2)!=LOW){sleep_enable();sleep_bod_disable();sei();sleep_cpu();sleep_disable();}else sei();
  detachInterrupt(digitalPinToInterrupt(2));ADCSRA=savedADC;
  link.listen();digitalWrite(A0,HIGH);digitalWrite(A1,HIGH);digitalWrite(A3,HIGH);pinMode(10,INPUT_PULLUP);
  mode=AUTO;outputs();tofOK=weightOK=false;delay(50);Wire.begin();Wire.setClock(100000);Wire.setWireTimeout(25000,true);initSensors();
  handArmed=handPresent=false;nearCount=farCount=0;storageOK=persist();logEvent(11);report();
}
void debugConsole(){
  if(!Serial.available())return;char c=Serial.read();
  if(c=='h')Serial.println(F("h help | p pins/status | i scan (MAINT) | r reinit (MAINT) | d debug toggle | a AUTO | m MAINT | s SLEEP | x pump STOP. No serial command starts pump."));
  if(c=='d')debugEnabled=!debugEnabled;
  if(c=='a')setMode(AUTO);if(c=='m')setMode(MAINTENANCE);if(c=='s')setMode(SLEEP);if(c=='x')stopNow();
  if(c=='p'){Serial.print(F("A4="));Serial.print(digitalRead(A4));Serial.print(F(" A5="));Serial.print(digitalRead(A5));Serial.print(F(" wake="));Serial.print(digitalRead(2));Serial.print(F(" queue="));Serial.print(Journal::count());Serial.print(F(" EEPROM="));Serial.println(storageOK);}
  if(c=='r' && mode==MAINTENANCE && !control.pump)initSensors();
  if(c=='i' && mode==MAINTENANCE && !control.pump){for(uint8_t a=1;a<127;a++){Wire.clearWireTimeoutFlag();if(probe(a)){Serial.print(F("I2C address decimal "));Serial.println(a);}if(Wire.getWireTimeoutFlag()){Serial.println(F("I2C timeout; scan stopped"));break;}}}
}
void automatic(){
  if(mode!=AUTO || control.state==1 || !(validity()&1)){nearCount=farCount=0;return;}
  if(observedTofAt==tofAt)return;
  observedTofAt=tofAt;
  if(distanceMM>=150){nearCount=0;if(farCount<3)farCount++;if(farCount>=3)handArmed=true;}
  else if(distanceMM>0 && distanceMM<120){farCount=0;if(nearCount<3)nearCount++;}
  else {nearCount=farCount=0;}
  if(nearCount>=3 && !handPresent){handPresent=true;logEvent(3);}
  if(farCount>=3 && handPresent){handPresent=false;logEvent(4);}
  if(storageOK && Journal::count()<=20 && handArmed && nearCount>=3 && validity()==3 && !wet() && weightDG>=MIN_LIQUID_DG && control.id<4294967292UL){
    uint32_t next=(control.id+2)&~1UL;startDispense(next);
  }
}
void setup(){
  digitalWrite(9,LOW);pinMode(9,OUTPUT);digitalWrite(8,LOW);pinMode(8,OUTPUT);
  const uint8_t ledPins[3]={PIN_LED_R,PIN_LED_G,PIN_LED_B};for(uint8_t p:ledPins){digitalWrite(p,LED_ACTIVE_HIGH?LOW:HIGH);pinMode(p,OUTPUT);}
  for(uint8_t p=A0;p<=A3;p++){digitalWrite(p,p==A2?LOW:HIGH);pinMode(p,OUTPUT);}
  pinMode(10,INPUT_PULLUP);pinMode(2,INPUT_PULLUP);Serial.begin(9600);link.begin(9600);
  uint8_t a[32],b[32];bool va=loadSlot(0,a),vb=loadSlot(1,b);
  if(va||vb){activeSlot=vb&&(!va||int32_t(get32(b+2)-get32(a+2))>0)?1:0;uint8_t* p=activeSlot?b:a;
    generation=get32(p+2);control.id=get32(p+6);control.before=(int32_t)get32(p+10);control.after=(int32_t)get32(p+14);control.state=p[18];control.afterValid=p[19];eventSeq=get32(p+21);mode=p[20]<=2?Mode(p[20]):MAINTENANCE;
    if(control.state==1){control.state=4;control.afterValid=false;storageOK=persist();}
  }else storageOK=persist();
  storageOK=storageOK&&Journal::healthy();
  // Record sequence recovery prevents reuse after a state-slot failure.
  uint8_t ev[40];for(uint8_t k=0;k<Journal::SLOTS;k++)if(Journal::read(k,ev)&&Journal::get(ev+1)>eventSeq)eventSeq=Journal::get(ev+1);
  mode=AUTO;outputs();
  delay(500);Wire.begin();Wire.setClock(100000);Wire.setWireTimeout(25000,true);initSensors();
  Serial.println(F("Sensitizer COMPLETE: actual sensors. h = debug help. AUTO green, MAINT blue, SLEEP red."));
  for(uint8_t p=11;p<=13;p++)if(p!=PIN_LED_R&&p!=PIN_LED_G&&p!=PIN_LED_B){pinMode(p,p==13?OUTPUT:INPUT_PULLUP);if(p==13)digitalWrite(p,LOW);}
  if(control.state==4 && control.id)logEvent(6);
  logEvent(1);periodicAt=millis();
}
void loop(){
  if(control.stopDue(millis(),wet(),PUMP_MS)){
    digitalWrite(9,LOW);control.stop(millis(),wet());rawCount=rawIndex=0;weightOK=false;
    if(control.state==4){storageOK=persist();logEvent(6);}
  }
  digitalWrite(9,control.pump&&storageOK&&!wet()?HIGH:LOW);outputs();
  if(!control.pump && mode!=SLEEP)sensors();
  if(control.finish(millis(),validity()&2,weightAt,weightDG)){storageOK=persist();logEvent(6);}
  for(uint8_t n=0;n<24&&link.available();n++){char c=link.read();if(c=='\n'){input[used]=0;if(!overflowed)command();used=0;overflowed=false;}else if(c!='\r'){if(used<sizeof(input)-1)input[used++]=c;else overflowed=true;}}
  if(!control.pump){
    debugConsole();automatic();
    if(!control.pump){
      if(mode!=SLEEP && wet()!=spillPrevious){spillPrevious=wet();logEvent(7);if(spillPrevious)beep(400);}
      if(mode!=SLEEP && validity()!=priorValidity){priorValidity=validity();logEvent(8);}
      if(mode!=SLEEP && millis()-periodicAt>=PERIODIC_LOG_MS){periodicAt=millis();logEvent(2);}
      if(millis()-eventSentAt>=300){eventSentAt=millis();sendEvent();}
    }
  }
  if(debugEnabled&&!control.pump&&millis()-debugAt>=2000){debugAt=millis();Serial.print(F("mode="));Serial.print(mode);Serial.print(F(" mm="));Serial.print(distanceMM);Serial.print(F(" weight_dg="));Serial.print(weightDG);Serial.print(F(" valid="));Serial.print(validity());Serial.print(F(" wet="));Serial.print(wet());Serial.print(F(" queue="));Serial.print(Journal::count());Serial.print(F(" lost="));Serial.println(dropped);}
  if(millis()-sentAt>=500){sentAt=millis();report();}
  if(sleepPending && millis()-sleepAt>=750 && !control.pump)sleepNow();
}
