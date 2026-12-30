#include <cassert>
#include <cstdio>
#include <string>
#include "../circle-app/sd_recording.h"
#include "../circle-app/settings_store.h"
using namespace pcstats_pi;
int main(){
    const char* id="11111111111111111111111111111111";
    pcstats_net::Frame f;strcpy(f.id,id);strcpy(f.session,"0123456789abcdef");strcpy(f.name,"Test");
    f.utc=kMinEpoch;
    RecordRow r[3];for(unsigned i=0;i<3;++i){f.seq=i;r[i]=makeRow(f,i*1000,0,RowKind::Sample);}
    const auto day=utcDay(f.utc);char name[128];snprintf(name,sizeof(name),"%s/%s/D%07u.psr",kLogRoot,id,day);
    SdRecording sd(true);
    assert(sd.append(id,day,r,1)==1&&fakeSdFiles[name].size()==100);
    fakeSdFailWrite=true;
    assert(sd.append(id,day,r+1,1)==0&&fakeSdFiles[name].size()==150);
    fakeSdFailWrite=false;
    assert(sd.append(id,day,r+1,1)==1&&fakeSdFiles[name].size()==200);
    fakeSdFailSync=true;assert(sd.append(id,day,r+2,1)==0&&fakeSdFiles[name].size()==300);
    fakeSdFailSync=false;assert(sd.append(id,day,r+2,1)==1&&fakeSdFiles[name].size()==300);
    fakeSdFailRead=true;assert(sd.append(id,day,r+2,1)==0&&fakeSdFiles[name].size()==300);
    fakeSdFailRead=false;
    assert(sd.append("../invalid",day,r,1)==0);
    f.utc+=31*kDayMs;f.seq++;auto later=makeRow(f,4000,0,RowKind::Sample);
    assert(sd.append(id,rowDay(later),&later,1)==1);
    f.utc=0;auto undated=makeRow(f,5000,0,RowKind::Sample);
    assert(sd.append(id,0,&undated,1)==1);
    const std::string unknown=std::string(kLogRoot)+"/"+id+"/undated.psr";
    fakeSdFiles[std::string(kLogRoot)+"/"+id+"/D0018263.psr"]={1,2,3}; // foreign data
    assert(!sd.pruneStep(0,0,30));
    for(unsigned i=0;i<25;++i)sd.pruneStep(i,kMinEpoch+31*kDayMs,30);
    assert(!fakeSdFiles.count(name)&&fakeSdFiles.count(unknown)&&sd.removed()==1);
    RecordingSettings s,t;s.days=7;s.mode=RecordMode::All;
    RecordingStore store(true);assert(store.save(s));
    s.days=14;fakeSdFailWrite=true;assert(!store.save(s));fakeSdFailWrite=false;
    RecordingStore reopened(true);assert(reopened.load(t)&&t.days==7&&t.mode==RecordMode::All);
    std::puts("Pi SD recording: partial tail recovery, uncertain sync retry, safe retention and settings passed");
}
