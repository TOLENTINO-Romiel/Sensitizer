#include <cassert>
#include "../EspComplete/Spool.h"
int main(){
 files.clear();Spool q;assert(q.begin());assert(q.append("first"));assert(q.append("second"));String s;assert(q.peek(s)&&s=="first");q.pop();assert(q.pending==1);
 // Reset before a segment is fully delivered replays its prefix, never skips an unsent record.
 Spool reboot;assert(reboot.begin());assert(reboot.pending==2);assert(reboot.peek(s)&&s=="first");reboot.pop();assert(reboot.peek(s)&&s=="second");reboot.pop();assert(files.empty());
 for(size_t cut=0;cut<14;cut++){
  files.clear();Spool w;assert(w.begin());assert(w.append("keep"));String name=w.tail;size_t boundary=files[name].size();assert(w.append("later"));files[name].resize(boundary+cut);
  Spool recover;assert(recover.begin());assert(recover.peek(s)&&s=="keep");recover.pop();if(cut<14)assert(!recover.peek(s));
 }
 files.clear();Spool bad;assert(bad.begin());assert(bad.append("keep"));files[bad.tail][8]^=1;Spool corrupted;assert(!corrupted.begin());assert(!files.empty());
 files.clear();Spool full;assert(full.begin());capacity=8190;assert(!full.append("no room"));capacity=262144;
 files.clear();Spool many;assert(many.begin());String large(900,'x');for(int i=0;i<40;i++)assert(many.append(large));assert(files.size()>1);int n=0;while(many.pending){if(many.peek(s)){assert(s==large);many.pop();n++;}}assert(n==40&&files.empty());
}
