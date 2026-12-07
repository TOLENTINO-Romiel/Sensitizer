#pragma once
#include <EEPROM.h>
#include <stdint.h>
namespace Journal {
const uint8_t SLOTS=24,SIZE=40; // EEPROM 64..1023, plus two state slots in 0..63
inline uint16_t crc(const uint8_t* b,uint8_t n){uint16_t c=0xFFFF;while(n--){c^=*b++;for(uint8_t k=0;k<8;k++)c=(c>>1)^((c&1)?0xA001:0);}return c;}
inline void put(uint8_t* p,uint32_t x){for(uint8_t k=0;k<4;k++)p[k]=x>>(8*k);}
inline uint32_t get(const uint8_t* p){uint32_t x=0;for(uint8_t k=0;k<4;k++)x|=uint32_t(p[k])<<(8*k);return x;}
inline bool read(uint8_t slot,uint8_t* b){for(uint8_t k=0;k<SIZE;k++)b[k]=EEPROM.read(64+slot*SIZE+k);return b[0]==0xE3&&b[39]==0xA5&&crc(b,37)==(uint16_t(b[37])|(uint16_t(b[38])<<8));}
inline bool empty(uint8_t slot){uint8_t mark=EEPROM.read(64+slot*SIZE+39);return mark!=0xA5;}
inline uint8_t count(){uint8_t n=0;for(uint8_t i=0;i<SLOTS;i++)if(!empty(i))n++;return n;}
inline bool healthy(){uint8_t b[SIZE];for(uint8_t i=0;i<SLOTS;i++)if(!empty(i)&&!read(i,b))return false;return true;}
inline bool write(uint8_t* b){
 for(uint8_t i=0;i<SLOTS;i++)if(empty(i)){
  b[0]=0xE3;uint16_t c=crc(b,37);b[37]=c;b[38]=c>>8;b[39]=0xA5;int a=64+i*SIZE;
  EEPROM.update(a+39,0);for(uint8_t k=0;k<39;k++)EEPROM.update(a+k,b[k]);EEPROM.update(a+39,0xA5);
  uint8_t verify[SIZE];return read(i,verify)&&!memcmp(b,verify,SIZE);
 }return false;
}
inline bool oldest(uint8_t* out){bool found=false;uint32_t best=0xFFFFFFFF;uint8_t b[SIZE];for(uint8_t i=0;i<SLOTS;i++)if(read(i,b)&&get(b+1)<best){best=get(b+1);memcpy(out,b,SIZE);found=true;}return found;}
inline void ack(uint32_t seq){uint8_t b[SIZE];for(uint8_t i=0;i<SLOTS;i++)if(read(i,b)&&get(b+1)==seq){EEPROM.update(64+i*SIZE+39,0);return;}}
}
