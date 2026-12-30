#pragma once
#include "telemetry_identity.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
namespace pcstats_net {
constexpr size_t MAX_PACKET=768, MAX_HOSTS=16;
constexpr uint32_t LOST_MS=6000;
struct Frame {
  char id[33]{},session[17]{},name[37]{};
  pad_telemetry::Identity cpu{},gpu{};
  uint32_t seq=0;uint64_t utc=0;
  pad_telemetry::Sample sample{};
  uint8_t faults=0;
  uint32_t down=0,up=0;
  bool downValid=false,upValid=false;
};
inline bool hexId(const char* s,size_t len){
  bool nonzero=false;
  for(size_t i=0;i<len;++i){const char c=s[i];if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;nonzero|=c!='0';}
  return nonzero&&s[len]=='\0';
}
// Restricted canonical JSON v1: fixed field order, bounded ASCII strings,
// unsigned integer or null, no escapes, no malloc. Reject untrusted packets.
class Parser {
  const char* p_;const char* end_;
 public:
  Parser(const char* p,size_t n):p_(p),end_(p+n){}
  bool lit(const char* s){const size_t n=strlen(s);if(size_t(end_-p_)<n||memcmp(p_,s,n))return false;p_+=n;return true;}
  bool str(char* out,size_t cap){
    if(!lit("\"")||!cap)return false;
    size_t n=0;while(p_<end_&&*p_!='"'){
      if(n+1>=cap||*p_<' '||*p_>'~'||*p_=='\\')return false;
      out[n++]=*p_++;
    }if(!lit("\""))return false;out[n]=0;return true;
  }
  bool num(uint64_t& v,uint64_t max,bool& valid,bool nullable=false){
    v=0;valid=false;if(nullable&&lit("null"))return true;
    if(p_==end_||*p_<'0'||*p_>'9')return false;
    if(*p_=='0'&&p_+1<end_&&p_[1]>='0'&&p_[1]<='9')return false;
    while(p_<end_&&*p_>='0'&&*p_<='9'){const uint64_t d=*p_++-'0';if(d>max||v>(max-d)/10)return false;v=v*10+d;}
    valid=true;return true;
  }
  bool done()const{return p_==end_;}
};
inline bool decode(const char* data,size_t len,Frame& out){
  if(!data||!len||len>MAX_PACKET)return false;
  Parser p(data,len);Frame f{};uint64_t n;bool valid;
  if(!p.lit("{\"v\":1,\"id\":")||!p.str(f.id,sizeof(f.id))||!hexId(f.id,32)||
     !p.lit(",\"session\":")||!p.str(f.session,sizeof(f.session))||!hexId(f.session,16)||
     !p.lit(",\"seq\":")||!p.num(n,0xffffffffu,valid))return false;
  f.seq=uint32_t(n);f.sample.sequence=uint8_t(n);
  if(!p.lit(",\"utc_ms\":")||!p.num(n,4102444799999ULL,valid,true)||(valid&&n<1577836800000ULL))return false;
  f.utc=valid?n:0;
  if(!p.lit(",\"name\":")||!p.str(f.name,sizeof(f.name))||!f.name[0])return false;
  for(const char* c=f.name;*c;++c)if(!((*c>='0'&&*c<='9')||(*c>='A'&&*c<='Z')||(*c>='a'&&*c<='z')||*c=='-'||*c=='_'))return false;
  if(!p.lit(",\"cpu\":")||!p.str(f.cpu.name,sizeof(f.cpu.name))||
     !p.lit(",\"gpu\":")||!p.str(f.gpu.name,sizeof(f.gpu.name))||
     !p.lit(",\"cv\":")||!p.num(n,2,valid))return false;
  f.cpu.vendor=pad_telemetry::Vendor(n);
  if(!p.lit(",\"gv\":")||!p.num(n,3,valid))return false;
  f.gpu.vendor=pad_telemetry::Vendor(n);
  if(!p.lit(",\"values\":["))return false;
  constexpr uint16_t max[]{2000,1000,2000,1000,1000,1000,1500,1500};
  for(unsigned i=0;i<8;++i){if(i&&!p.lit(","))return false;if(!p.num(n,max[i],valid,true))return false;if(valid){f.sample.valid|=1u<<i;f.sample.values[i]=uint16_t(n);}}
  if(!p.lit("],\"faults\":")||!p.num(n,3,valid))return false;
  f.faults=uint8_t(n);if(((f.sample.valid>>6)&f.faults)!=0)return false;
  if(!p.lit(",\"down_kib_s\":")||!p.num(n,1024000000,valid,true))return false;
  f.down=uint32_t(n);f.downValid=valid;
  if(!p.lit(",\"up_kib_s\":")||!p.num(n,1024000000,valid,true)||!p.lit("}")||!p.done())return false;
  f.up=uint32_t(n);f.upValid=valid;out=f;return true;
}
struct Host {
  Frame frame{};char priorSession[17]{};
  uint32_t received=0,ip=0,packets=0,gaps=0;
  bool used=false;
  bool live(uint32_t now)const{return used&&uint32_t(now-received)<LOST_MS;}
};
// Slots never move during a boot, so recorder queues are permanently tied to
// the same machine. More than MAX_HOSTS new identities are refused, not evicted.
class Directory {
  Host entries_[MAX_HOSTS]{};
  unsigned count_=0;
 public:
  unsigned count()const{return count_;}
  uint32_t rejected=0;
  const Host& at(unsigned i)const{return entries_[i];}
  int find(const char* id)const{for(unsigned i=0;i<count_;++i)if(!strcmp(entries_[i].frame.id,id))return int(i);return -1;}
  int receive(const Frame& f,uint32_t now,uint32_t ip){
    int idx=find(f.id);
    if(idx<0){
      if(count_>=MAX_HOSTS){++rejected;return -1;}
      idx=int(count_++);auto& h=entries_[idx];h.used=true;h.frame=f;h.received=now;h.ip=ip;h.packets=1;return idx;
    }
    auto& h=entries_[idx];
    if(h.ip!=ip&&h.live(now)){++rejected;return -1;} // possible duplicate ID, wait for old source to expire
    if(!strcmp(h.frame.session,f.session)){
      const uint32_t forward=f.seq-h.frame.seq;
      if(!forward||forward>=0x80000000u){++rejected;return -1;}
      const uint32_t missed=forward-1;
      h.gaps=UINT32_MAX-h.gaps<missed?UINT32_MAX:h.gaps+missed;
    }else{
      if(!strcmp(h.priorSession,f.session)){++rejected;return -1;}
      memcpy(h.priorSession,h.frame.session,sizeof(h.priorSession));
    }
    h.frame=f;h.received=now;h.ip=ip;++h.packets;return idx;
  }
};
enum class RecordMode:uint8_t { Off, Displayed, Selected, All };
struct Options{
  char selected[33]{},record[8][33]{};
  RecordMode mode=RecordMode::Displayed;
  bool wanted(const char* id,bool sd)const{
    if(!sd||!hexId(id,32))return false;
    if(mode==RecordMode::Off)return false;
    if(mode==RecordMode::All)return true;
    if(mode==RecordMode::Displayed)return !strcmp(selected,id);
    for(const auto& r:record)if(!strcmp(r,id))return true;
    return false;
  }
  bool toggle(const char* id){
    if(!hexId(id,32))return false;
    for(auto& r:record)if(!strcmp(r,id)){r[0]=0;return true;}
    for(auto& r:record)if(!r[0]){memcpy(r,id,33);return true;}
    return false;
  }
};
}
