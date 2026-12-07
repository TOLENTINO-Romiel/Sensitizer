/* One-time ESP filesystem initialization. DESTRUCTIVE only after typing FORMAT.
   Use the SAME flash size / filesystem layout as EspComplete. Do not use to
   troubleshoot a mounted filesystem with unsent data; export/recover it first.
*/
#include <LittleFS.h>
char line[12];uint8_t used=0;
void setup(){Serial.begin(115200);LittleFS.setConfig(LittleFSConfig().setAutoFormat(false));Serial.println();Serial.print("Physical flash bytes: ");Serial.println(ESP.getFlashChipRealSize());if(LittleFS.begin()){FSInfo i;LittleFS.info(i);Serial.print("Filesystem already mounted; free bytes: ");Serial.println(i.totalBytes-i.usedBytes);LittleFS.end();}else Serial.println("Filesystem did not mount.");Serial.println("Typing FORMAT erases ALL files in this partition. Only proceed for a confirmed new/empty partition.");}
void loop(){while(Serial.available()){char c=Serial.read();if(c=='\n'){line[used]=0;if(!strcmp(line,"FORMAT")){Serial.println(LittleFS.format()?"Format succeeded. Upload EspComplete with SAME flash settings.":"Format FAILED.");}else Serial.println("No action.");used=0;}else if(c!='\r'&&used<sizeof(line)-1)line[used++]=c;}yield();}
