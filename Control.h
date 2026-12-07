#pragma once
#include <stdint.h>
struct Control {
  uint32_t id=0,started=0,stopped=0;
  int32_t before=0,after=0;
  uint8_t state=0; // 0 ready, 1 running/settling, 2 completed, 3 rejected, 4 interrupted
  bool pump=false,afterValid=false;
  bool accept(uint32_t n,uint32_t now,int32_t weight,bool safe){
    if(!n || n<=id || state==1)return false;
    id=n;before=weight;after=0;afterValid=false;
    state=safe?1:3;started=now;stopped=0;return true;
  }
  bool stopDue(uint32_t now,bool wet,uint16_t duration){return pump && (wet || now-started>=duration);}
  void stop(uint32_t now,bool fault){pump=false;stopped=now;if(fault)state=4;}
  bool finish(uint32_t now,bool weightValid,uint32_t weightAt,int32_t weight){
    if(state!=1 || pump)return false;
    if(now-stopped>=1000 && weightValid && int32_t(weightAt-stopped)>0){after=weight;afterValid=true;state=2;return true;}
    if(now-stopped>=4000){state=4;return true;}
    return false;
  }
};
