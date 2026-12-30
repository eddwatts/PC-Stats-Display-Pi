#include <cassert>
#include <cstdio>
#include "../circle-app/settings_store.h"
using namespace pcstats_pi;
int main() {
    Settings s,stored;
    SettingsStore a(true);
    assert(!a.load(s));
    strcpy(s.ssid,"Private network");s.security=Security::WPA2;s.psk[0]=9;
    assert(a.save(s));
    s.fahrenheit=true;assert(a.save(s));
    SettingsStore b(true);assert(b.load(stored)&&stored.fahrenheit);
    s.fahrenheit=false;fakeSdFailWrite=true;assert(!b.save(s));fakeSdFailWrite=false;
    SettingsStore c(true);assert(c.load(stored)&&stored.fahrenheit);
    assert(c.wpa(stored));
    const auto original=fakeSdFiles["SD:/wpa_supplicant.conf"];
    assert(c.wpa(stored)&&fakeSdFiles["SD:/wpa_supplicant.conf"]==original);
    c.forgetGenerated(); assert(!fakeSdFiles.count("SD:/wpa_supplicant.conf"));
    SettingsStore noSd(false);assert(!noSd.save(s)&&!noSd.load(stored));
    std::puts("Settings SD test double: alternate slots, partial write recovery, WPA config and missing SD passed");
}
