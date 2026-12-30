#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "telemetry_protocol.h"

namespace pcstats_web {
constexpr size_t BUFFER_BYTES=12288;
constexpr uint32_t BIN_MS=30000, WINDOW_MS=12*60*60*1000u;
constexpr size_t BINS=WINDOW_MS/BIN_MS+2;
constexpr unsigned MAX_POINTS=241;
inline bool intervalValid(unsigned n){return n==1||n==2||n==5||n==10||n==30||n==60;}
inline bool retentionValid(unsigned n){return n>=1&&n<=30;}
// JSON writer: all network labels are treated as data, never injected as markup.
class Json {
 public:
  char* data;size_t cap,len=0;bool ok=true;
  Json(char* b,size_t n,size_t initial=0):data(b),cap(n),len(initial){if(cap>len)data[len]=0;else ok=false;}
  void raw(const char* f,...){
    if(!ok)return;
    va_list a;va_start(a,f);int n=vsnprintf(data+len,cap-len,f,a);va_end(a);
    if(n<0||size_t(n)>=cap-len){ok=false;return;}len+=size_t(n);
  }
  void str(const char* s){
    raw("\"");
    for(;*s&&ok;++s){unsigned c=uint8_t(*s);
      if(c=='"'||c=='\\')raw("\\%c",c);
      else if(c<32||c>126)raw("\\u%04x",c);
      else if(len+1<cap){data[len++]=char(c);data[len]=0;}
      else ok=false;
    }raw("\"");
  }
  void value(bool valid,uint16_t v){if(valid)raw("%u.%u",v/10,v%10);else raw("null");}
};
// Independent 30-second mean bins per stable source slot, including gaps.
// Storage is lazy PSRAM; failure merely disables the web trend for that host.
struct Point {uint32_t ms;uint16_t values[8];uint8_t valid;};
class Trend {
  Point* points_=nullptr;size_t count_=0,head_=0;
  uint32_t base_=0;bool started_=false;
  uint32_t sum_[8]{};uint16_t n_[8]{};
  void finish(){
    if(!started_||!points_)return;
    Point p{};p.ms=base_;
    for(unsigned i=0;i<8;++i)if(n_[i]){p.valid|=1u<<i;p.values[i]=uint16_t(sum_[i]/n_[i]);}
    points_[(head_+count_)%BINS]=p;
    if(count_==BINS)head_=(head_+1)%BINS;else ++count_;
  }
 public:
  void attach(Point* p){points_=p;count_=head_=0;started_=false;}
  bool ready()const{return points_!=nullptr;}
  void sample(const pad_telemetry::Sample& s,uint32_t now){
    if(!points_)return;
    if(!started_||uint32_t(now-base_)>=BIN_MS){
      if(started_)finish();
      base_=now;started_=true;memset(sum_,0,sizeof(sum_));memset(n_,0,sizeof(n_));
    }
    for(unsigned i=0;i<8;++i)if((s.valid&(1u<<i))&&n_[i]<65535){sum_[i]+=s.values[i];++n_[i];}
  }
  // Return line-only aggregates, never interpolate missing epochs.
  void json(Json& j,unsigned metric,uint32_t span,uint32_t now)const{
    j.raw("{\"span_ms\":%lu,\"bin_ms\":%lu,\"points\":[",(unsigned long)span,(unsigned long)BIN_MS);
    if(!points_||metric>=8){j.raw("]}");return;}
    const uint32_t step=span>BIN_MS*(MAX_POINTS-1)?(span+MAX_POINTS-2)/(MAX_POINTS-1):BIN_MS;
    bool comma=false;
    // Fixed time buckets, not uniform array indices: gaps remain null.
    size_t idx=0;
    while(idx<count_&&uint32_t(now-points_[(head_+idx)%BINS].ms)>span)++idx;
    unsigned buckets=(span+step-1)/step;
    for(unsigned k=0;k<buckets;++k){
      uint32_t upper=span-k*step,lower=upper>step?upper-step:0;
      uint32_t sum=0,n=0;
      while(idx<count_){
        const Point& p=points_[(head_+idx)%BINS];
        uint32_t age=now-p.ms;if(age<lower||(age==lower&&lower!=0))break;
        ++idx;if(age<=upper&&(p.valid&(1u<<metric))){sum+=p.values[metric];++n;}
      }
      if(started_&&uint32_t(now-base_)<=upper&&(uint32_t(now-base_)>lower||lower==0)&&n_[metric]){
        sum+=sum_[metric]/n_[metric];++n;
      }
      if(comma)j.raw(",");
      comma=true;j.raw("[%lu,",(unsigned long)(span-upper+(upper-lower)/2));j.value(n!=0,n?uint16_t(sum/n):0);j.raw("]");
    }
    j.raw("]}");
  }
};
}
