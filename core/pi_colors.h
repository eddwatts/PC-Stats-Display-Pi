#pragma once
#include "telemetry_identity.h"
namespace pcstats_pi {
// Preserve the ESP32 display's wire vendor IDs and exact palette. New hardware
// names can be recognised locally without requiring a Sensor Service update.
inline char lowerAscii(char c) {return c>='A'&&c<='Z'?char(c+32):c;}
inline bool containsAscii(const char* text,const char* needle) {
    if(!text||!needle||!*needle)return false;
    for(;*text;++text) {
        const char* a=text,*b=needle;
        while(*a&&*b&&lowerAscii(*a)==lowerAscii(*b)){++a;++b;}
        if(!*b)return true;
    }
    return false;
}
inline uint32_t hardwareColor(const pad_telemetry::Identity& id) {
    using namespace pad_telemetry;
    if(id.vendor!=Unknown)return color(id.vendor);
    if(containsAscii(id.name,"qualcomm")||containsAscii(id.name,"snapdragon")||containsAscii(id.name,"adreno"))return 0xE4B84D;
    if(containsAscii(id.name,"intel"))return color(Intel);
    if(containsAscii(id.name,"amd")||containsAscii(id.name,"ryzen")||containsAscii(id.name,"radeon"))return color(Amd);
    if(containsAscii(id.name,"nvidia")||containsAscii(id.name,"geforce")||containsAscii(id.name,"quadro"))return color(Nvidia);
    return color(Unknown);
}
inline uint32_t metricColor(unsigned channel,const pad_telemetry::Identity& cpu,const pad_telemetry::Identity& gpu) {
    if(channel>=6)return 0xF59E0B; // physical cable probe, not a CPU/GPU vendor
    return hardwareColor(channel==0||channel==1||channel==4?cpu:gpu);
}
}
