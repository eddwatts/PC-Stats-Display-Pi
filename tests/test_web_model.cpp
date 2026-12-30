#include <cassert>
#include <string>
#include <vector>
#include "web_model.h"
using namespace pcstats_web;
int main(){
  char buf[BUFFER_BYTES];Json j(buf,sizeof(buf));j.str("a\"b\\c\n");assert(std::string(buf)=="\"a\\\"b\\\\c\\u000a\"");
  Json tiny(buf,4);tiny.str("long");assert(!tiny.ok);
  assert(intervalValid(1)&&intervalValid(60)&&!intervalValid(3)&&retentionValid(30)&&!retentionValid(31));
  std::vector<Point> a(BINS),b(BINS);Trend x,y;x.attach(a.data());y.attach(b.data());
  pad_telemetry::Sample s{};s.valid=1;s.values[0]=200;x.sample(s,1);s.values[0]=400;x.sample(s,1000);
  s.values[0]=701;y.sample(s,1000);s.values[0]=500;x.sample(s,31000);
  // Offline gap, no zero fabrication; the last unsampled bin stays visible.
  Json q(buf,sizeof(buf));x.json(q,0,600000,180000);std::string out(buf);
  assert(q.ok&&out.find("30.0")!=std::string::npos&&out.find("50.0")!=std::string::npos&&out.find("null")!=std::string::npos&&out.find("70.1")==std::string::npos);
  Json r(buf,sizeof(buf));y.json(r,0,600000,180000);assert(std::string(buf).find("70.1")!=std::string::npos);
  Json missing(buf,sizeof(buf));x.json(missing,7,600000,180000);assert(std::string(buf).find("50.0")==std::string::npos);
  // millis wrap and full ring.
  x.attach(a.data());s.values[0]=330;x.sample(s,UINT32_MAX-20000);s.values[0]=340;x.sample(s,10001);
  Json wrap(buf,sizeof(buf));x.json(wrap,0,600000,11000);assert(std::string(buf).find("33.0")!=std::string::npos&&std::string(buf).find("34.0")!=std::string::npos);
  x.attach(a.data());for(size_t i=0;i<BINS*3;++i)x.sample(s,uint32_t(i*BIN_MS));Json full(buf,sizeof(buf));x.json(full,0,WINDOW_MS,uint32_t(BINS*3*BIN_MS));assert(full.ok&&full.len<BUFFER_BYTES);
  puts("PASS web trend: independent PC bins, missing samples, JSON bounds, rollover and 12-hour history");
}
