#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace pcstats_pi {
enum class NetMode:uint8_t { Auto=0, Ethernet=1, Wifi=2 };
enum class Security:uint8_t { None=0, Open=1, WPA2=2 };
struct Settings {
    NetMode mode=NetMode::Auto;
    Security security=Security::None;
    bool fahrenheit=false;
    char country[3]="GB";
    char ssid[33]{};
    char preferred[33]{};
    uint8_t psk[32]{};
};
inline bool printable(const char* s,size_t min,size_t max) {
    size_t n=0;
    for(;n<=max && s[n];++n) if(uint8_t(s[n])<32 || uint8_t(s[n])>126) return false;
    return n>=min && n<=max;
}
inline bool hexChar(char c) { return (c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F'); }
inline bool validId(const char* s) {
    if(!s[0]) return true;
    if(!printable(s,32,32)) return false;
    for(unsigned i=0;i<32;++i) if(!hexChar(s[i])) return false;
    return true;
}
inline bool validCountry(const char* s) {
    return s[0]>='A'&&s[0]<='Z'&&s[1]>='A'&&s[1]<='Z'&&!s[2];
}
inline bool validSsid(const char* s) {
    // Circle's ctl parser handles spaces, but not every arbitrary binary SSID.
    if(!printable(s,1,32)) return false;
    return strchr(s,'\\')==nullptr && strchr(s,'"')==nullptr;
}
inline bool valid(const Settings& s) {
    if(unsigned(s.mode)>2 || unsigned(s.security)>2 || !validCountry(s.country) || !validId(s.preferred)) return false;
    if(s.security==Security::None) return !s.ssid[0];
    return validSsid(s.ssid);
}
inline bool hasWifi(const Settings& s) { return s.security!=Security::None && validSsid(s.ssid); }
inline bool chooseWifi(const Settings& s,bool ethernetLink) {
    return s.mode==NetMode::Wifi || (s.mode==NetMode::Auto && !ethernetLink && hasWifi(s));
}
inline char hexDigit(unsigned n) { return "0123456789abcdef"[n&15]; }
inline unsigned hexValue(char c) { return c<='9'?unsigned(c-'0'):unsigned((c|32)-'a'+10); }
inline void hexEncode(const uint8_t* p,size_t n,char* out) {
    for(size_t i=0;i<n;++i) { out[i*2]=hexDigit(p[i]>>4); out[i*2+1]=hexDigit(p[i]); }
    out[n*2]=0;
}
inline bool hexPsk(const char* text,uint8_t* psk) {
    if(!printable(text,64,64)) return false;
    for(unsigned i=0;i<64;++i) if(!hexChar(text[i])) return false;
    for(unsigned i=0;i<32;++i) psk[i]=uint8_t((hexValue(text[i*2])<<4)|hexValue(text[i*2+1]));
    return true;
}
inline uint32_t read32(const uint8_t* p) {
    return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
}
inline unsigned read16(const uint8_t* p) { return unsigned(p[0])|(unsigned(p[1])<<8); }
inline void write32(uint8_t* p,uint32_t v) { for(unsigned i=0;i<4;++i) p[i]=uint8_t(v>>(8*i)); }
inline uint32_t crc(const uint8_t* p,size_t n) {
    uint32_t c=~0u;
    while(n--) { c^=*p++; for(unsigned i=0;i<8;++i) c=(c>>1)^(0xedb88320u & (0u-(c&1u))); }
    return ~c;
}
// Fixed, endian-defined wire format. Two alternating sectors/files with CRC.
// Layout: magic+generation, mode/unit/auth, country, SSID, ID, key, CRC.
constexpr size_t kSettingsBytes=8+3+2+33+33+32+4;
inline void encodeSettings(const Settings& s,uint32_t generation,uint8_t (&p)[kSettingsBytes]) {
    memset(p,0,sizeof(p)); memcpy(p,"PST3",4); write32(p+4,generation);
    p[8]=uint8_t(s.mode); p[9]=s.fahrenheit?1:0; p[10]=uint8_t(s.security);
    memcpy(p+11,s.country,2); memcpy(p+13,s.ssid,strlen(s.ssid));
    memcpy(p+46,s.preferred,strlen(s.preferred));
    if(s.security==Security::WPA2) memcpy(p+79,s.psk,32);
    write32(p+111,crc(p,111));
}
inline bool decodeSettings(const uint8_t (&p)[kSettingsBytes],Settings& s,uint32_t& generation) {
    if(memcmp(p,"PST3",4)||read32(p+111)!=crc(p,111)||p[9]>1||p[45]||p[78]) return false;
    Settings candidate;
    candidate.mode=NetMode(p[8]); candidate.fahrenheit=p[9]!=0; candidate.security=Security(p[10]);
    memcpy(candidate.country,p+11,2); memcpy(candidate.ssid,p+13,33);
    memcpy(candidate.preferred,p+46,33); memcpy(candidate.psk,p+79,32);
    if(!valid(candidate)) return false;
    s=candidate; generation=read32(p+4); return true;
}
inline bool generationNewer(uint32_t a,uint32_t b) { return a!=b && uint32_t(a-b)<0x80000000u; }

// WPA configuration text contains hex SSID and PSK; never inject raw user text.
// A WPA2 PSK is a credential even though the original password is not stored.
inline bool makeWpaConfig(const Settings& s,char* output,size_t cap) {
    if(!valid(s)||!hasWifi(s)) return false;
    char ssid[65],key[65];
    hexEncode(reinterpret_cast<const uint8_t*>(s.ssid),strlen(s.ssid),ssid);
    hexEncode(s.psk,32,key);
    const char* parts[]={"country=",s.country,"\nnetwork={\nssid=",ssid,
        "\nscan_ssid=1\n",s.security==Security::Open?"key_mgmt=NONE\n":
        "proto=RSN\nkey_mgmt=WPA-PSK\npsk=",s.security==Security::Open?"":key,
        s.security==Security::Open?"":"\n","}\n"};
    size_t pos=0;
    for(const char* part:parts) {
        const size_t n=strlen(part); if(n>=cap-pos) return false;
        memcpy(output+pos,part,n); pos+=n;
    }
    output[pos]=0; return true;
}

// The pinned Circle driver provides Broadcom escan result messages. Read only
// the stable version/length/capability/SSID prefix, with explicit bounds.
struct AccessPoint { char ssid[33]{}; bool secured=false; };
class ScanList {
    AccessPoint aps_[32]{};
    unsigned count_=0;
public:
    void clear(){ count_=0; }
    unsigned count() const { return count_; }
    const AccessPoint& at(unsigned i) const { return aps_[i]; }
    void ingest(const uint8_t* p,size_t n) {
        if(n<12) return;
        size_t pos=12;
        const unsigned count=read16(p+10);
        for(unsigned i=0;i<count && pos+19<=n;++i) {
            const auto* b=p+pos;
            const uint32_t length=read32(b+4);
            if(length<51||length>n-pos) break;
            const unsigned size=b[18];
            if(read32(b)==109 && size>=1 && size<=32) {
                AccessPoint candidate;
                memcpy(candidate.ssid,b+19,size);
                candidate.secured=(read16(b+16)&0x10)!=0;
                if(strlen(candidate.ssid)==size && validSsid(candidate.ssid)) {
                    bool duplicate=false;
                    for(unsigned j=0;j<count_;++j)
                        if(!strcmp(aps_[j].ssid,candidate.ssid)&&aps_[j].secured==candidate.secured) duplicate=true;
                    if(!duplicate&&count_<32) aps_[count_++]=candidate;
                }
            }
            pos+=length;
        }
    }
};
}
