#pragma once
#include "history.h"
#include "temperature_units.h"
#include "graph_bins.h"

namespace pcstats_pi {
constexpr unsigned GRAPH_POINTS=360;
constexpr int32_t NO_POINT=INT32_MIN;
constexpr uint32_t GRAPH_RANGES[]={600000u,1800000u,3600000u,10800000u,21600000u,43200000u};
constexpr const char* GRAPH_LABELS[]={"10 min","30 min","1 hour","3 hours","6 hours","12 hours"};
constexpr const char* CHANNELS[]={"CPU temperature","CPU load","GPU temperature","GPU load",
                                  "RAM usage","VRAM usage","Cable 1 temperature","Cable 2 temperature"};
inline int32_t displayed(unsigned channel,uint16_t raw,pcstats_units::TemperatureUnit unit) {
    return pcstats_units::isTemperature(channel) ? pcstats_units::displayTenths(raw,unit) : raw;
}
struct GraphInfo {
    unsigned samples=0;
    int32_t peak=NO_POINT;
    int32_t minimum=0;
    int32_t maximum=1000;
};
inline GraphInfo makeGraph(const pcstats::History& history,unsigned channel,uint32_t now,
                          uint32_t window,pcstats_units::TemperatureUnit unit,
                          int32_t* points,unsigned n) {
    GraphInfo info{};
    for (unsigned i=0;i<n;++i) points[i]=NO_POINT;
    if (!n || !window || channel>=8) return info;
    const bool temp=pcstats_units::isTemperature(channel);
    int32_t upper=temp ? 1200 : 1000;
    for (size_t i=0;i<history.size();++i) {
        const auto& e=history.at(i);
        const uint32_t age=now-e.ms;
        if (age>window) continue;
        unsigned bin=unsigned(uint64_t(window-age)*(n-1)/window);
        // Faults/invalid samples never turn into a zero measurement.
        if (!(e.valid&(1u<<channel))) { points[bin]=NO_POINT; continue; }
        const int32_t value=displayed(channel,e.values[channel],unit);
        points[bin]=pcstats::chartBin(points[bin],value,temp,NO_POINT);
        if (value>info.peak) info.peak=value;
        if (temp && e.values[channel]>upper) upper=((e.values[channel]+99)/100)*100;
        ++info.samples;
    }
    info.minimum=displayed(channel,0,unit);
    info.maximum=displayed(channel,uint16_t(upper),unit);
    return info;
}
}
