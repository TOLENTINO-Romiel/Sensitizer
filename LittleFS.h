#pragma once
#include <map>
#include <vector>
#include <memory>
#include <string>
#include <cstring>
#include <cstdio>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <algorithm>
class String:public std::string {
public:using std::string::string;using std::string::operator=;String()=default;String(const std::string& s):std::string(s){}
 bool startsWith(const char* p)const{return rfind(p,0)==0;}bool endsWith(const char* p)const{size_t n=strlen(p);return size()>=n&&compare(size()-n,n,p)==0;}
 int lastIndexOf(char c)const{auto p=rfind(c);return p==npos?-1:int(p);}String substring(size_t p)const{return substr(p);}
};
inline std::map<std::string,std::string> files;
inline uint32_t capacity=262144;
struct FSInfo{uint32_t totalBytes,usedBytes;};
struct LittleFSConfig{LittleFSConfig& setAutoFormat(bool){return *this;}};
enum SeekMode{SeekSet};
class File {
 std::string name;bool opened=false;uint32_t cursor=0;
public:
 File()=default;File(const String& n,const char* mode):name(n){if(mode[0]=='a'){files[name];opened=true;cursor=files[name].size();}else opened=files.count(name);}
 explicit operator bool()const{return opened;}
 uint32_t size()const{return files.at(name).size();}uint32_t position()const{return cursor;}
 bool seek(uint32_t p,SeekMode){if(p>size())return false;cursor=p;return true;}
 size_t readBytes(char* out,size_t n){n=std::min(n,size_t(size()-cursor));memcpy(out,files[name].data()+cursor,n);cursor+=n;return n;}
 int read(){return cursor<size()?(unsigned char)files[name][cursor++]:-1;}
 size_t write(char c){files[name].push_back(c);cursor++;return 1;}
 size_t print(const String& s){files[name].append(s);cursor+=s.size();return s.size();}
 size_t print(const char* s){return print(String(s));}
 void flush(){}void close(){opened=false;}
 bool truncate(uint32_t p){files[name].resize(p);cursor=p;return true;}
};
class Dir {
 std::vector<std::string> names;int pos=-1;
public:Dir()=default;Dir(const String& p){for(auto& f:files)if(f.first.rfind(std::string(p)+"/",0)==0)names.push_back(f.first);}
 bool next(){return ++pos<int(names.size());}String fileName()const{return names[pos].substr(names[pos].find_last_of('/')+1);}
};
struct FS {
 void setConfig(LittleFSConfig){}bool begin(){return true;}bool exists(const String& p){return p=="/complete-q"||files.count(p);}bool mkdir(const char*){return true;}
 File open(const String& p,const char* mode){return File(p,mode);}Dir openDir(const String& p){return Dir(p);}
 bool info(FSInfo& i){i.totalBytes=capacity;i.usedBytes=0;for(auto& f:files)i.usedBytes+=f.second.size();return true;}
 bool remove(const String& p){return files.erase(p);}
};
inline FS LittleFS;
