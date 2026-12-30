#pragma once
#include <fatfs/ff.h>
#include "core/pi_settings.h"
#include "core/pi_recording.h"

namespace pcstats_pi {
class SettingsStore {
    bool mounted_;
    int slot_=-1;
    uint32_t generation_=0;
    static const char* path(unsigned i) { return i?"SD:/pcstats1.cfg":"SD:/pcstats0.cfg"; }
public:
    static bool read(const char* name,void* data,unsigned size) {
        FIL file;
        if(f_open(&file,name,FA_READ)!=FR_OK) return false;
        UINT got=0;
        const bool ok=f_size(&file)==size && f_read(&file,data,size,&got)==FR_OK && got==size;
        return f_close(&file)==FR_OK && ok;
    }
    static bool write(const char* name,const void* data,unsigned size) {
        FIL file;
        if(f_open(&file,name,FA_CREATE_ALWAYS|FA_WRITE)!=FR_OK) return false;
        UINT written=0;
        const bool ok=f_write(&file,data,size,&written)==FR_OK && written==size && f_sync(&file)==FR_OK;
        return f_close(&file)==FR_OK && ok;
    }
    explicit SettingsStore(bool mounted):mounted_(mounted){}
    bool available() const { return mounted_; }
    bool load(Settings& s) {
        if(!mounted_) return false;
        for(unsigned i=0;i<2;++i) {
            uint8_t data[kSettingsBytes]; Settings value; uint32_t gen;
            if(read(path(i),data,sizeof(data))&&decodeSettings(data,value,gen)
                &&(slot_<0||generationNewer(gen,generation_))) {
                s=value; slot_=int(i); generation_=gen;
            }
        }
        return slot_>=0;
    }
    bool save(const Settings& s) {
        if(!mounted_||!valid(s)) return false;
        const unsigned next=slot_==0?1:0;
        const uint32_t gen=generation_+1;
        uint8_t data[kSettingsBytes],verify[kSettingsBytes];
        encodeSettings(s,gen,data);
        if(!write(path(next),data,sizeof(data))||!read(path(next),verify,sizeof(verify))
            ||memcmp(data,verify,sizeof(data))) return false;
        slot_=int(next); generation_=gen; return true;
    }
    bool wpa(const Settings& s) {
        if(!mounted_) return false;
        char data[256]{},existing[256]{};
        if(!makeWpaConfig(s,data,sizeof(data))) return false;
        const unsigned size=unsigned(strlen(data));
        constexpr const char* file="SD:/wpa_supplicant.conf";
        if(read(file,existing,size)&&!memcmp(existing,data,size)) return true;
        return write(file,data,size)&&read(file,existing,size)&&!memcmp(existing,data,size);
    }
    void forgetGenerated() { if(mounted_) f_unlink("SD:/wpa_supplicant.conf"); }
};
class RecordingStore {
    bool mounted_;
    int slot_=-1;
    uint32_t generation_=0;
    static const char* path(unsigned i){return i?"SD:/pcstats-rec1.cfg":"SD:/pcstats-rec0.cfg";}
public:
    explicit RecordingStore(bool mounted):mounted_(mounted){}
    bool load(RecordingSettings& s) {
        if(!mounted_)return false;
        for(unsigned i=0;i<2;++i) {
            uint8_t bytes[kRecordingSettingsBytes];RecordingSettings value;uint32_t gen;
            if(SettingsStore::read(path(i),bytes,sizeof(bytes))&&decodeRecording(bytes,value,gen)&&
               (slot_<0||generationNewer(gen,generation_))) {s=value;slot_=int(i);generation_=gen;}
        }
        return slot_>=0;
    }
    bool save(const RecordingSettings& s) {
        if(!mounted_||!validRecording(s))return false;
        const unsigned next=slot_==0?1:0;
        uint8_t bytes[kRecordingSettingsBytes],verify[kRecordingSettingsBytes];
        encodeRecording(s,generation_+1,bytes);
        if(!SettingsStore::write(path(next),bytes,sizeof(bytes))||!SettingsStore::read(path(next),verify,sizeof(verify))||
           memcmp(bytes,verify,sizeof(bytes)))return false;
        slot_=int(next);++generation_;return true;
    }
};
}
