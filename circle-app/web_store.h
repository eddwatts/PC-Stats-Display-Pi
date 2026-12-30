#pragma once
#include "settings_store.h"
#include "core/pi_web.h"
namespace pcstats_pi {
class WebStore {
    bool mounted_;int slot_=-1;uint32_t gen_=0;
    static const char* path(unsigned n){return n?"SD:/pcstats-web1.cfg":"SD:/pcstats-web0.cfg";}
public:
    explicit WebStore(bool mounted):mounted_(mounted){}
    bool load(WebSettings& s) {
        if(!mounted_)return false;
        for(unsigned i=0;i<2;++i){uint8_t b[kWebSettingsBytes];WebSettings v;uint32_t g;
            if(SettingsStore::read(path(i),b,sizeof(b))&&decodeWeb(b,v,g)&&(slot_<0||generationNewer(g,gen_))){s=v;slot_=int(i);gen_=g;}}
        return slot_>=0;
    }
    bool save(const WebSettings& s) {
        if(!mounted_||(s.enabled&&!s.configured))return false;
        unsigned i=slot_==0?1:0;uint8_t b[kWebSettingsBytes],check[kWebSettingsBytes];encodeWeb(s,gen_+1,b);
        if(!SettingsStore::write(path(i),b,sizeof(b))||!SettingsStore::read(path(i),check,sizeof(check))||memcmp(b,check,sizeof(b)))return false;
        slot_=int(i);++gen_;return true;
    }
};
}
