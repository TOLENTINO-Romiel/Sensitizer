#pragma once
#include <LittleFS.h>
// CRC-framed, append-only 16 KiB segments. No unsent record is overwritten.
class Spool {
 public:
  bool ok=false;uint32_t pending=0,acked=0;String head,tail;uint32_t offset=0,next=1;
  static uint16_t crc(const uint8_t* p,size_t n){uint16_t c=0xFFFF;while(n--){c^=*p++;for(uint8_t i=0;i<8;i++)c=(c>>1)^((c&1)?0xA001:0);}return c;}
  int frame(File& f,String& body){
    if(f.position()==f.size())return 0;
    if(f.size()-f.position()<8)return -1;
    char h[9]={};if(f.readBytes(h,8)!=8)return -1;
    for(uint8_t i=0;i<8;i++)if(!isxdigit(h[i]))return -2;
    char n[5]={};memcpy(n,h,4);uint32_t len=strtoul(n,nullptr,16),sum=strtoul(h+4,nullptr,16);
    if(len==0||len>1400)return -2;
    if(f.size()-f.position()<len+1)return -1;
    body="";body.reserve(len);for(uint32_t i=0;i<len;i++)body+=(char)f.read();
    if(f.read()!='\n'||crc((const uint8_t*)body.c_str(),body.length())!=sum)return -2;
    return 1;
  }
  bool begin(){
    LittleFS.setConfig(LittleFSConfig().setAutoFormat(false));
    if(!LittleFS.begin())return false;
    if(!LittleFS.exists("/complete-q")&&!LittleFS.mkdir("/complete-q"))return false;
    String last;Dir d=LittleFS.openDir("/complete-q");
    while(d.next()){String p=d.fileName();if(!p.endsWith(".log"))continue;if(!p.startsWith("/"))p="/complete-q/"+p;if(p>last)last=p;uint32_t n=strtoul(p.substring(p.lastIndexOf('/')+1).c_str(),nullptr,16);if(n>=next)next=n+1;}
    d=LittleFS.openDir("/complete-q");
    while(d.next()){
      String p=d.fileName();if(!p.endsWith(".log"))continue;if(!p.startsWith("/"))p="/complete-q/"+p;
      File f=LittleFS.open(p,"r+");if(!f)return false;String body;
      while(true){uint32_t good=f.position();int rc=frame(f,body);if(rc==0)break;if(rc==1){pending++;continue;}if(rc==-1&&p==last){if(!f.truncate(good))return false;f.flush();break;}return false;}
    }
    ok=true;return true;
  }
  uint32_t freeBytes(){FSInfo i;if(!LittleFS.info(i))return 0;return i.totalBytes-i.usedBytes;}
  bool append(const String& body){
    if(!ok||body.length()>1400||freeBytes()<8192)return false;
    if(tail.length()){File f=LittleFS.open(tail,"r");if(!f||f.size()+body.length()+9>16384)tail="";}
    if(!tail.length()){char name[40];snprintf(name,sizeof(name),"/complete-q/%08lX.log",(unsigned long)next++);tail=name;}
    File f=LittleFS.open(tail,"a");if(!f){ok=false;return false;}uint32_t pos=f.size();
    char h[9];snprintf(h,sizeof(h),"%04X%04X",(unsigned)body.length(),crc((const uint8_t*)body.c_str(),body.length()));
    bool written=f.print(h)==8&&f.print(body)==body.length()&&f.write('\n')==1;f.flush();f.close();
    File check=LittleFS.open(tail,"r");String readback;if(!written||!check||!check.seek(pos,SeekSet)||frame(check,readback)!=1||readback!=body){ok=false;return false;}
    ++pending;return true;
  }
  bool peek(String& body){
    if(!ok)return false;
    if(!head.length()){Dir d=LittleFS.openDir("/complete-q");while(d.next()){String p=d.fileName();if(!p.endsWith(".log"))continue;if(!p.startsWith("/"))p="/complete-q/"+p;if(!head.length()||p<head)head=p;}offset=0;}
    if(!head.length())return false;
    File f=LittleFS.open(head,"r");if(!f||!f.seek(offset,SeekSet)){ok=false;return false;}
    int rc=frame(f,body);if(rc==1)return true;
    if(rc==0){f.close();LittleFS.remove(head);if(head==tail)tail="";head="";offset=0;return false;}
    ok=false;return false;
  }
  void pop(){
    File f=LittleFS.open(head,"r");String body;if(!f||!f.seek(offset,SeekSet)||frame(f,body)!=1){ok=false;return;}
    offset=f.position();bool done=offset==f.size();f.close();if(pending)pending--;acked++;
    if(done){if(!LittleFS.remove(head)){ok=false;return;}if(head==tail)tail="";head="";offset=0;}
    // Read offset deliberately stays in RAM: reboot replays a partial segment; server deduplicates.
  }
};
