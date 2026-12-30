#include <cassert>
#include <cstdio>
#include "pi_settings.h"
using namespace pcstats_pi;
int main(){
    Settings s,t;
    assert(valid(s)&&!hasWifi(s)&&!chooseWifi(s,false));
    strcpy(s.ssid,"Lab WiFi"); s.security=Security::WPA2; s.fahrenheit=true;
    strcpy(s.preferred,"1234567890abcdef1234567890abcdef");
    assert(valid(s)&&chooseWifi(s,false)&&!chooseWifi(s,true));
    s.mode=NetMode::Wifi; assert(chooseWifi(s,true));
    s.mode=NetMode::Ethernet; assert(!chooseWifi(s,false));
    s.mode=NetMode::Auto;
    assert(hexPsk("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",s.psk));
    assert(!hexPsk("wrong",s.psk));
    uint8_t wire[kSettingsBytes]; encodeSettings(s,0xffffffff,wire);
    uint32_t gen=0;
    assert(decodeSettings(wire,t,gen)&&gen==0xffffffff&&t.fahrenheit&&strcmp(t.ssid,"Lab WiFi")==0);
    assert(!memcmp(t.psk,s.psk,sizeof(s.psk)));
    assert(generationNewer(0,0xffffffff)&&!generationNewer(0xffffffff,0));
    wire[22]^=1; assert(!decodeSettings(wire,t,gen)); wire[22]^=1;
    wire[9]=3; write32(wire+111,crc(wire,111)); assert(!decodeSettings(wire,t,gen));
    char conf[256]; assert(makeWpaConfig(s,conf,sizeof(conf)));
    assert(strstr(conf,"country=GB\n")&&strstr(conf,"ssid=4c61622057694669\n")&&strstr(conf,"key_mgmt=WPA-PSK\n"));
    assert(strstr(conf,"psk=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));
    assert(!strstr(conf,"Lab WiFi"));
    s.security=Security::Open; assert(makeWpaConfig(s,conf,sizeof(conf))&&!strstr(conf,"psk="));
    assert(!makeWpaConfig(s,conf,5));
    assert(!validSsid("hello\nnetwork")&&!validSsid("hello\\world")&&!validCountry("gb"));
    ScanList list;
    uint8_t scan[128]{}; write32(scan+12,109); write32(scan+16,64);
    scan[10]=1; scan[12+16]=0x10; scan[12+18]=6; memcpy(scan+12+19,"Office",6);
    list.ingest(scan,76); assert(list.count()==1&&list.at(0).secured&&strcmp(list.at(0).ssid,"Office")==0);
    list.ingest(scan,76); assert(list.count()==1);
    list.ingest(scan,20); assert(list.count()==1);
    scan[12+18]=32; write32(scan+16,20); list.ingest(scan,76); assert(list.count()==1);
    std::puts("Pi settings: mode, key encoding, CRC, generation and bounded scan passed");
}
