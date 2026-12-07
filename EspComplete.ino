 /* Actual sensor gateway, verified HTTPS, persistent event outbox and sleep/wake.
   Install ArduinoJson 6.21.5 via Library Manager, in addition to the ESP8266 board core.
*/
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <time.h>
#include <ArduinoJson.h>
#include "Spool.h"
#include "TrustAnchors.h"
#include "Secrets.h"
extern "C" {
#include <user_interface.h>
}
Spool spool;BearSSL::X509List roots(TRUST_ROOTS);BearSSL::Session tlsSession;
char buffer[192];uint16_t used=0;bool overflow=false,have=false,asleep=false;
uint32_t serialAt=0,reportCount=0,pollAt=0,uploadAt=0,reconnectAt=0,lastStored=0,heartbeatAt=0,heartbeatSeq=0;
unsigned long commandId=0,dropped=0;long reading=0,beforeWeight=0,afterWeight=0;
int state=0,distance=-1,pump=0,spill=1,storage=0,valid=0,afterValid=0,mode=1,mcuQueue=0,rgb=0,buzzer=0,debug=1;
int lastHttp=0;uint32_t failedWrites=0;String device,boot;
void diag(const String& s){if(debug){Serial.print(F("# "));Serial.println(s);}}
int nibble(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:-1;}
uint32_t get32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
void receiveEvent(const char* text){
  if(!spool.ok||strlen(text)!=80)return;uint8_t b[40];
  for(uint8_t i=0;i<40;i++){int a=nibble(text[2*i]),c=nibble(text[2*i+1]);if(a<0||c<0)return;b[i]=(a<<4)|c;}
  if(b[0]!=0xE3||b[39]!=0xA5||Spool::crc(b,37)!=(uint16_t(b[37])|(uint16_t(b[38])<<8)))return;
  uint32_t seq=get32(b+1);if(!seq)return;
  if(seq>lastStored){
    StaticJsonDocument<1024> d;d["kind"]="event";d["device"]=device;d["event_id"]="a-"+String(seq);d["seq"]=seq;
    d["uptime_ms"]=get32(b+5);d["command_id"]=get32(b+9);d["weight_dg"]=(int32_t)get32(b+13);
    d["before_dg"]=(int32_t)get32(b+17);d["after_dg"]=(int32_t)get32(b+21);d["distance_mm"]=(int16_t)(uint16_t(b[25])|(uint16_t(b[26])<<8));
    d["type"]=b[27];d["mode"]=b[28];d["valid"]=b[29];d["state"]=b[30];d["spill"]=b[31];d["pump"]=b[32];d["after_valid"]=b[33];d["rgb"]=b[34];d["buzzer"]=b[35];
    d["gateway_received_utc"]=time(nullptr)>=1704067200?(uint32_t)time(nullptr):0;
    d["source"]="actual_sensors";String body;serializeJson(d,body);
    if(!spool.append(body)){failedWrites++;return;}lastStored=seq;
  }
  Serial.print(F("A,"));Serial.println(seq);
}
void receive(){
  while(Serial.available()){
    char c=Serial.read();if(c=='\n'){
      buffer[used]=0;
      if(!overflow&&!strncmp(buffer,"E,",2))receiveEvent(buffer+2);
      else if(!overflow){
        unsigned long id,lost;long r,b,a;int s,d,p,w,e,v,av,m,q,col,bz,dbg;char extra;
        if(sscanf(buffer,"V2,%lu,%ld,%d,%d,%d,%d,%d,%d,%ld,%ld,%d,%d,%d,%lu,%d,%d,%d%c",&id,&r,&s,&d,&p,&w,&e,&v,&b,&a,&av,&m,&q,&lost,&col,&bz,&dbg,&extra)==17 &&
           r>=-150000&&r<=150000&&s>=0&&s<=4&&d>=-1&&d<=8190&&m>=0&&m<=2&&v>=0&&v<=3&&q>=0&&q<=24 && (p==0||p==1)&&(w==0||w==1)&&(e==0||e==1)&&(av==0||av==1)){
          commandId=id;reading=r;state=s;distance=d;pump=p;spill=w;storage=e;valid=v;beforeWeight=b;afterWeight=a;afterValid=av;mode=m;mcuQueue=q;dropped=lost;rgb=col;buzzer=bz;debug=dbg;
          asleep=m==0;have=true;serialAt=millis();reportCount++;
        }
      }
      used=0;overflow=false;
    }else if(c!='\r'){if(used<sizeof(buffer)-1)buffer[used++]=c;else overflow=true;}
  }
}
String post(const String& body){
  BearSSL::WiFiClientSecure client;client.setTrustAnchors(&roots);client.setSession(&tlsSession);
  HTTPClient http;http.setTimeout(4500);http.setReuse(false);http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if(!http.begin(client,API_URL))return "";http.addHeader("Content-Type","application/json");http.addHeader("X-API-Key",API_KEY);
  lastHttp=http.POST(body);String reply=lastHttp==200&&http.getSize()>=0&&http.getSize()<=160?http.getString():"";
  if(lastHttp!=200)diag("HTTP "+String(lastHttp));http.end();receive();return reply;
}
void heartbeat(){
  StaticJsonDocument<1400> d;d["kind"]="state";d["device"]=device;d["boot"]=boot;d["source"]="actual_sensors";
  d["id"]=commandId;d["reading_dg"]=reading;d["before_dg"]=beforeWeight;d["after_dg"]=afterWeight;d["after_valid"]=afterValid;
  d["state"]=state;d["distance_mm"]=distance;d["pump"]=pump;d["spill"]=spill;d["storage_ok"]=storage;d["valid"]=asleep?0:valid;d["mode"]=mode;
  d["serial_fresh"]=have&&(asleep||millis()-serialAt<2000);d["sleep_confirmed"]=asleep;d["mcu_queue"]=mcuQueue;d["dropped"]=dropped;
  d["fs_ok"]=spool.ok;d["fs_free"]=spool.ok?spool.freeBytes():0;d["queued"]=spool.pending;d["failed_writes"]=failedWrites;d["rgb"]=rgb;d["buzzer"]=buzzer;d["debug"]=debug;
  d["rssi"]=WiFi.RSSI();d["heap"]=ESP.getFreeHeap();d["flash_bytes"]=ESP.getFlashChipRealSize();d["last_http"]=lastHttp;
  String body;serializeJson(d,body);unsigned long sentId=commandId;uint32_t began=millis();String response=post(body);
  if(!response.startsWith("C,")||millis()-began>7000)return;
  unsigned long id;char action,extra;if(sscanf(response.c_str(),"C,%lu,%c%c",&id,&action,&extra)!=2||!(id&1)||id<=commandId)return;
  if(action=='W'&&(asleep||!have||millis()-serialAt>2000)){
    digitalWrite(2,LOW);delay(100);digitalWrite(2,HIGH);
    uint32_t start=millis();while(asleep&&millis()-start<3500){receive();delay(1);}
  }
  uint32_t count=reportCount,wait=millis();while(reportCount==count&&millis()-wait<650){receive();delay(1);}
  if(!have||asleep||reportCount==count||millis()-serialAt>1000||commandId!=sentId)return;
  if(action=='D'&&(spill||valid!=3||!storage||!spool.ok||spool.freeBytes()<8192))return;
  if(strchr("DUMSWROBQ",action)){Serial.print(F("C,"));Serial.print(id);Serial.print(',');Serial.println(action);}
}
void upload(){String body;if(!spool.peek(body))return;StaticJsonDocument<1536> d;if(deserializeJson(d,body)){spool.ok=false;return;}String expected="ACK:"+d["event_id"].as<String>();if(post(body)==expected)spool.pop();}
void sleepHeartbeat(){
  if(!asleep||millis()-heartbeatAt<180000)return;heartbeatAt=millis();
  StaticJsonDocument<768> d;d["kind"]="event";d["device"]=device;d["event_id"]="s-"+boot+"-"+String(++heartbeatSeq);d["seq"]=0;d["uptime_ms"]=millis();d["command_id"]=commandId;
  d["weight_dg"]=reading;d["before_dg"]=0;d["after_dg"]=0;d["distance_mm"]=-1;d["type"]=14;d["mode"]=0;d["valid"]=0;d["state"]=state;d["spill"]=spill;d["pump"]=0;d["after_valid"]=0;d["rgb"]=rgb;d["buzzer"]=0;
  d["gateway_received_utc"]=time(nullptr)>=1704067200?(uint32_t)time(nullptr):0;d["source"]="actual_sensors";String body;serializeJson(d,body);if(!spool.append(body))failedWrites++;
}
void setup(){
  digitalWrite(2,HIGH);pinMode(2,OUTPUT);Serial.setRxBufferSize(2048);Serial.begin(9600);Serial.setDebugOutput(false);
  device=String("sensitizer-")+String(ESP.getChipId(),HEX)+"-"+String(EVENT_EPOCH);
  boot=String(os_random(),HEX)+"-"+String(os_random(),HEX);spool.begin();
  WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);WiFi.begin(WIFI_SSID,WIFI_PASS);
  configTime(0,0,"pool.ntp.org","time.google.com","time.cloudflare.com");
  diag("Complete firmware; flash="+String(ESP.getFlashChipRealSize())+" FS="+String(spool.ok)+" queued="+String(spool.pending));
}
void loop(){
  receive();sleepHeartbeat();
  if(WiFi.status()==WL_CONNECTED&&time(nullptr)>=1704067200){
    if(millis()-pollAt>=2000){pollAt=millis();heartbeat();}
    if(millis()-uploadAt>=700){uploadAt=millis();upload();}
  }else if(WiFi.status()!=WL_CONNECTED&&millis()-reconnectAt>=10000){reconnectAt=millis();WiFi.reconnect();}
  yield();
}
