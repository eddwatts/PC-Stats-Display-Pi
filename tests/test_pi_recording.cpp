#include <cassert>
#include <cstdio>
#include <vector>
#include <string>
#include "pi_recording.h"
using namespace pcstats_pi;
static pcstats_net::Frame frame(unsigned id,uint32_t seq,uint64_t utc=kMinEpoch){
    pcstats_net::Frame f;
    snprintf(f.id,sizeof(f.id),"%032x",id);strcpy(f.session,"0123456789abcdef");
    strcpy(f.name,"Test-PC");f.seq=seq;f.utc=utc;
    f.sample.valid=0x3f;f.sample.values[0]=542;f.sample.values[1]=123;f.downValid=true;
    return f;
}
struct Sink:RecordingSink{
    struct Item{std::string id;uint32_t day;RecordRow row;};
    std::vector<Item> rows;bool fail=false;unsigned max=0;
    unsigned append(const char* id,uint32_t day,const RecordRow* r,unsigned n)override{
        assert(n<=kWriteRows);if(n>max)max=n;if(fail)return 0;
        for(unsigned i=0;i<n;++i){assert(validRow(r[i])&&rowDay(r[i])==day);rows.push_back({id,day,r[i]});}
        return n;
    }
};
int main(){
    RecordingSettings s,t;assert(validRecording(s)&&s.days==30&&s.mode==RecordMode::Displayed);
    auto a=frame(1,1),b=frame(2,1);assert(s.wanted(a.id,a.id)&&!s.wanted(b.id,a.id));
    s.mode=RecordMode::Selected;assert(s.toggle(b.id)&&s.wanted(b.id,a.id)&&!s.wanted(a.id,a.id));
    uint8_t bytes[kRecordingSettingsBytes];uint32_t gen=0;encodeRecording(s,8,bytes);
    assert(decodeRecording(bytes,t,gen)&&gen==8&&t.contains(b.id));bytes[30]^=1;assert(!decodeRecording(bytes,t,gen));
    auto row=makeRow(a,10,0,RowKind::Sample);assert(validRow(row)&&get64(row.bytes+4)==a.utc&&row.bytes[39]==1);
    a.utc=0;row=makeRow(a,20,kMinEpoch+1234,RowKind::Sample);assert(row.bytes[39]==2&&get64(row.bytes+4)==kMinEpoch+1234);
    row=makeRow(a,20,0,RowKind::Sample);assert(rowDay(row)==0&&validRow(row));
    row.bytes[21]^=1;assert(!validRow(row));
    static Recorder recorder;Sink sink;
    for(unsigned i=0;i<60;++i){
        auto f=frame(1,i,kMinEpoch+i*1000);recorder.offer(0,f,true,i*1000,0);
        if(i<59)assert(!recorder.step(sink,i*1000));
    }
    assert(recorder.queued()==60&&!recorder.step(sink,59999));
    assert(recorder.step(sink,60000)&&recorder.queued()==28&&sink.max==32);
    assert(recorder.step(sink,60001)&&recorder.queued()==0&&recorder.saved()==60);
    // Loss flush, independent host, one event, then resumed sample.
    recorder.offer(1,frame(2,2),true,60001,0);
    recorder.tick(66001,kMinEpoch+66001);
    while(recorder.step(sink,66001)){}
    bool lostA=false,lostB=false;
    for(auto& x:sink.rows)if(x.row.bytes[38]==uint8_t(RowKind::Lost)){lostA|=x.id==a.id;lostB|=x.id==b.id;}
    assert(lostA&&lostB&&recorder.queued()==0);
    recorder.tick(68000,0);assert(recorder.queued()==0);
    auto f=frame(1,61,kMinEpoch+70000);f.faults=1;
    recorder.offer(0,f,true,70000,0);
    assert(recorder.queued()==3);sink.fail=true;
    assert(recorder.step(sink,70000)&&recorder.queued()==3&&recorder.errors()==1);
    assert(!recorder.step(sink,70001));sink.fail=false;
    assert(recorder.step(sink,75000)&&recorder.queued()==0);
    assert(sink.rows[sink.rows.size()-3].row.bytes[38]==uint8_t(RowKind::Resumed));
    assert(sink.rows[sink.rows.size()-2].row.bytes[38]==uint8_t(RowKind::FaultChanged));
    // A day's rows must never be mixed at the midnight boundary.
    f.faults=0;f.utc=kMinEpoch+kDayMs-1;f.seq++;
    recorder.offer(0,f,true,76000,0);
    f.utc++;f.seq++;recorder.offer(0,f,true,77000,0);
    while(recorder.step(sink,78000)){}
    assert(sink.rows[sink.rows.size()-1].day!=sink.rows[sink.rows.size()-2].day);
    std::puts("Pi recorder: modes, CRC, 60s batching, loss/fault flush, retry and midnight passed");
}
