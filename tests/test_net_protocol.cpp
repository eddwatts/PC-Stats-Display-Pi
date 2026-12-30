#include <cassert>
#include <string>
#include "net_protocol.h"
using namespace pcstats_net;
static constexpr char fixture[]=R"({"v":1,"id":"0123456789abcdef0123456789abcdef","session":"0123456789abcdef","seq":7,"utc_ms":1798502401000,"name":"TEST-PC","cpu":"ABC","gpu":"","cv":0,"gv":0,"values":[523,null,null,900,500,null,null,412],"faults":1,"down_kib_s":null,"up_kib_s":null})";
int main(){
 Frame f{};assert(decode(fixture,strlen(fixture),f));assert(f.sample.valid==0x99&&f.sample.values[0]==523&&f.sample.values[7]==412&&f.faults==1);
 for(size_t i=0;i<strlen(fixture);++i)assert(!decode(fixture,i,f));
 auto bad=std::string(fixture);bad.replace(bad.find("523"),3,"2001");assert(!decode(bad.data(),bad.size(),f));
 bad=fixture;bad.replace(bad.find("TEST-PC"),7,"../evil");assert(!decode(bad.data(),bad.size(),f));
 bad=fixture;bad.replace(bad.find("null,null,412"),13,"null,123,412");assert(!decode(bad.data(),bad.size(),f));
 bad=std::string(769,'x');assert(!decode(bad.data(),bad.size(),f));
 assert(decode(fixture,strlen(fixture),f));
 Directory hosts;assert(hosts.receive(f,100,1)==0);assert(hosts.receive(f,200,1)<0);
 f.seq=6;assert(hosts.receive(f,200,1)<0);f.seq=9;assert(hosts.receive(f,300,1)==0);assert(hosts.at(0).gaps==1);
 f.seq=10;assert(hosts.receive(f,301,2)<0);
 assert(!hosts.at(0).live(6300));assert(hosts.receive(f,6301,2)==0);
 auto original=f;strcpy(f.session,"1111111111111111");f.seq=1;assert(hosts.receive(f,6302,2)==0);
 assert(hosts.receive(original,6303,2)<0);
 auto b=f;strcpy(b.id,"22222222222222222222222222222222");strcpy(b.name,"TEST-PC");assert(hosts.receive(b,6500,3)==1);
 assert(hosts.find(b.id)==1&&hosts.find(f.id)==0);
 Options opt;strcpy(opt.selected,f.id);assert(opt.wanted(f.id,true)&&!opt.wanted(b.id,true)&&!opt.wanted(f.id,false));
 opt.mode=RecordMode::All;assert(opt.wanted(f.id,true)&&opt.wanted(b.id,true)&&!opt.wanted(b.id,false));
 opt.mode=RecordMode::Selected;assert(opt.toggle(b.id)&&opt.wanted(b.id,true)&&!opt.wanted(f.id,true));assert(opt.toggle(b.id)&&!opt.wanted(b.id,true));
 opt.mode=RecordMode::Off;assert(!opt.wanted(f.id,true));
 for(unsigned i=2;i<MAX_HOSTS;++i){snprintf(b.id,sizeof(b.id),"%032x",i);assert(hosts.receive(b,6500,i+10)==int(i));}
 strcpy(b.id,"99999999999999999999999999999999");assert(hosts.receive(b,6500,99)<0);
}
