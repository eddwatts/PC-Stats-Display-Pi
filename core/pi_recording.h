#pragma once
#include "pi_settings.h"
#include "net_protocol.h"

namespace pcstats_pi {
using RecordMode=pcstats_net::RecordMode;
constexpr uint8_t kRetentionChoices[]={1,7,14,30,60,90};
struct RecordingSettings {
    RecordMode mode=RecordMode::Displayed;
    uint8_t days=30;
    char record[8][33]{};
    bool wanted(const char* id,const char* displayed) const {
        if(!pcstats_net::hexId(id,32))return false;
        if(mode==RecordMode::All)return true;
        if(mode==RecordMode::Displayed)return displayed&&strcmp(id,displayed)==0;
        if(mode==RecordMode::Selected)
            for(const auto& entry:record)if(!strcmp(entry,id))return true;
        return false;
    }
    bool contains(const char* id) const {
        if(!id||!*id)return false;
        for(const auto& entry:record)if(!strcmp(entry,id))return true;
        return false;
    }
    bool toggle(const char* id) {
        if(!id||strlen(id)!=32||!pcstats_net::hexId(id,32))return false;
        for(auto& entry:record)if(!strcmp(entry,id)){memset(entry,0,sizeof(entry));return true;}
        for(auto& entry:record)if(!entry[0]){memcpy(entry,id,33);return true;}
        return false;
    }
};
inline bool validRecording(const RecordingSettings& s) {
    if(unsigned(s.mode)>3)return false;
    bool days=false; for(auto d:kRetentionChoices)days|=s.days==d;
    if(!days)return false;
    for(unsigned i=0;i<8;++i) {
        const auto& id=s.record[i];
        if(id[32]||(id[0]&&!pcstats_net::hexId(id,32)))return false;
        for(unsigned j=0;j<i&&id[0];++j)if(!strcmp(s.record[j],id))return false;
    }
    return true;
}
// Independent from PST3 Wi-Fi preferences (no migration required).
constexpr size_t kRecordingSettingsBytes=8+2+8*33+4;
inline void encodeRecording(const RecordingSettings& s,uint32_t gen,uint8_t (&wire)[kRecordingSettingsBytes]) {
    memset(wire,0,sizeof(wire));memcpy(wire,"PRC4",4);write32(wire+4,gen);
    wire[8]=uint8_t(s.mode);wire[9]=s.days;
    memcpy(wire+10,s.record,sizeof(s.record));
    write32(wire+sizeof(wire)-4,crc(wire,sizeof(wire)-4));
}
inline bool decodeRecording(const uint8_t (&wire)[kRecordingSettingsBytes],RecordingSettings& s,uint32_t& gen) {
    if(memcmp(wire,"PRC4",4)||read32(wire+sizeof(wire)-4)!=crc(wire,sizeof(wire)-4))return false;
    RecordingSettings x; x.mode=RecordMode(wire[8]);x.days=wire[9];memcpy(x.record,wire+10,sizeof(x.record));
    if(!validRecording(x))return false;
    s=x;gen=read32(wire+4);return true;
}

constexpr uint64_t kMinEpoch=1577836800000ULL,kMaxEpoch=4102444799999ULL;
constexpr uint64_t kDayMs=86400000ULL;
inline bool validEpoch(uint64_t t){return t>=kMinEpoch&&t<=kMaxEpoch;}
inline uint32_t utcDay(uint64_t t){return validEpoch(t)?uint32_t(t/kDayMs):0;}
inline void put16(uint8_t* p,uint16_t n){p[0]=uint8_t(n);p[1]=uint8_t(n>>8);}
inline void put64(uint8_t* p,uint64_t n){write32(p,uint32_t(n));write32(p+4,uint32_t(n>>32));}
inline uint64_t get64(const uint8_t* p){return uint64_t(read32(p))|(uint64_t(read32(p+4))<<32);}
enum class RowKind:uint8_t { Sample=0,Lost=1,Resumed=2,FaultChanged=3 };
enum class ClockSource:uint8_t { Unknown=0,Sender=1,Ntp=2 };
// Portable, explicitly little-endian 100-byte CRC-protected rows.
// Each row retains friendly name (including historical changes). Directory
// supplies immutable machine id; sender session & seq identify the sample.
struct RecordRow {uint8_t bytes[100]{};};
static_assert(sizeof(RecordRow)==100,"record size");
inline RecordRow makeRow(const pcstats_net::Frame& f,uint32_t now,uint64_t ntp,RowKind kind) {
    RecordRow r; auto* p=r.bytes;memcpy(p,"PSR4",4);
    const bool event=kind==RowKind::Lost;
    const uint64_t utc=!event&&validEpoch(f.utc)?f.utc:validEpoch(ntp)?ntp:0;
    put64(p+4,utc);write32(p+12,now);write32(p+16,f.seq);
    for(unsigned i=0;i<8;++i)put16(p+20+2*i,event?0:f.sample.values[i]);
    p[36]=event?0:f.sample.valid;p[37]=event?0:f.faults;p[38]=uint8_t(kind);
    p[39]=uint8_t(!utc?ClockSource::Unknown:!event&&validEpoch(f.utc)?ClockSource::Sender:ClockSource::Ntp);
    for(unsigned i=0;i<8;++i)p[40+i]=uint8_t((hexValue(f.session[i*2])<<4)|hexValue(f.session[i*2+1]));
    write32(p+48,event?0:f.down);write32(p+52,event?0:f.up);
    p[56]=event?0:uint8_t((f.downValid?1:0)|(f.upValid?2:0));
    memcpy(p+60,f.name,strlen(f.name)); // bounded, canonical 36-byte name
    write32(p+96,crc(p,96));return r;
}
inline bool validRow(const RecordRow& r) {
    const auto* p=r.bytes;
    return !memcmp(p,"PSR4",4)&&p[38]<=3&&p[39]<=2&&p[37]<=3&&p[56]<=3&&
        (get64(p+4)==0?p[39]==0:validEpoch(get64(p+4))&&p[39]!=0)&&
        read32(p+96)==crc(p,96);
}
inline uint32_t rowDay(const RecordRow& r){return utcDay(get64(r.bytes+4));}
inline bool sameRow(const RecordRow& a,const RecordRow& b){return !memcmp(a.bytes,b.bytes,sizeof(a.bytes));}

// One bounded buffer per permanently allocated machine slot. A full or failed
// card never blocks reception waiting for unbounded storage or allocates more.
constexpr unsigned kQueueRows=96,kWriteRows=32;
constexpr uint32_t kFlushMs=60000,kRetryMs=5000;
class RecordingSink {
public:
    virtual ~RecordingSink()=default;
    // Return confirmed prefix; 0 means keep rows and retry after backoff.
    virtual unsigned append(const char* id,uint32_t day,const RecordRow* rows,unsigned count)=0;
};
class Recorder {
    struct Queue {
        RecordRow rows[kQueueRows]{};
        pcstats_net::Frame last{};
        uint32_t first=0,received=0,sampled=0,retry=0;
        unsigned count=0;
        bool active=false,lost=false,force=false,failed=false,sampleSeen=false;
    };
    Queue q_[pcstats_net::MAX_HOSTS]{};
    unsigned next_=0;
    uint32_t saved_=0,dropped_=0,errors_=0;
    void enqueue(Queue& q,const pcstats_net::Frame& f,uint32_t now,uint64_t utc,RowKind k,bool force) {
        if(q.count==kQueueRows){if(dropped_!=UINT32_MAX)++dropped_;q.force=true;return;}
        if(!q.count)q.first=now;
        q.rows[q.count++]=makeRow(f,now,utc,k);
        q.force|=force||q.count==kQueueRows;
    }
public:
    unsigned queued()const{unsigned n=0;for(const auto& q:q_)n+=q.count;return n;}
    uint32_t saved()const{return saved_;}
    uint32_t dropped()const{return dropped_;}
    uint32_t errors()const{return errors_;}
    void requestFlush(){for(auto& q:q_)if(q.count)q.force=true;}
    void offer(unsigned index,const pcstats_net::Frame& f,bool wanted,uint32_t now,uint64_t utc) {
        if(index>=pcstats_net::MAX_HOSTS)return;
        auto& q=q_[index];
        if(!wanted){if(q.active)q.force=true;q.active=false;q.lost=false;q.sampleSeen=false;return;}
        const bool wasActive=q.active,wasLost=q.lost;
        const bool sessionChanged=wasActive&&strcmp(q.last.session,f.session);
        const bool faultChanged=(!wasActive?f.faults!=0:q.last.faults!=f.faults);
        q.active=true;q.lost=false;q.received=now;q.last=f;
        if(wasLost||sessionChanged)enqueue(q,f,now,utc,RowKind::Resumed,true);
        if(faultChanged)enqueue(q,f,now,utc,RowKind::FaultChanged,true);
        if(!q.sampleSeen||sessionChanged||wasLost||uint32_t(now-q.sampled)>=1000) {
            enqueue(q,f,now,utc,RowKind::Sample,false);q.sampled=now;q.sampleSeen=true;
        }
    }
    void disable(unsigned i){if(i<pcstats_net::MAX_HOSTS){auto& q=q_[i];if(q.active)q.force=true;q.active=false;q.lost=false;q.sampleSeen=false;}}
    void tick(uint32_t now,uint64_t utc) {
        for(auto& q:q_)if(q.active&&!q.lost&&uint32_t(now-q.received)>=pcstats_net::LOST_MS) {
            q.lost=true; enqueue(q,q.last,now,utc,RowKind::Lost,true);
        }
    }
    // Exactly one machine/date and at most 3.2kB per call. Round-robin and
    // backoff avoid starving other PCs if one file/card has a persistent fault.
    bool step(RecordingSink& sink,uint32_t now) {
        for(unsigned j=0;j<pcstats_net::MAX_HOSTS;++j) {
            unsigned i=(next_+j)%pcstats_net::MAX_HOSTS;
            auto& q=q_[i];
            if(!q.count||(!q.force&&uint32_t(now-q.first)<kFlushMs)||
               (q.failed&&uint32_t(now-q.retry)<kRetryMs))continue;
            q.force=true; next_=(i+1)%pcstats_net::MAX_HOSTS;
            const uint32_t day=rowDay(q.rows[0]);
            unsigned n=1;while(n<q.count&&n<kWriteRows&&rowDay(q.rows[n])==day)++n;
            unsigned done=sink.append(q.last.id,day,q.rows,n);
            if(done>n)done=0;
            if(done){saved_+=done;q.count-=done;memmove(q.rows,q.rows+done,q.count*sizeof(RecordRow));}
            if(done<n){q.failed=true;q.retry=now;if(errors_!=UINT32_MAX)++errors_;}
            else q.failed=false;
            if(!q.count)q.force=false;
            return true;
        }
        return false;
    }
};
}
