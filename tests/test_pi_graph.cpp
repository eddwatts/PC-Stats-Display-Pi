#include <cassert>
#include <cstdio>
#include "pi_graph.h"
using namespace pcstats_pi;
int main() {
    pcstats::HistoryEntry buffer[32]{};
    pcstats::History history;
    history.attach(buffer,32);
    pad_telemetry::Sample s{};
    s.valid=3; s.values[0]=600; s.values[1]=600;
    history.record(s,1000);
    s.values[0]=500; s.values[1]=100;
    history.record(s,2000);
    s.values[0]=1300;
    history.record(s,9000);
    int32_t bins[5];
    auto info=makeGraph(history,0,10000,10000,pcstats_units::TemperatureUnit::Celsius,bins,5);
    assert(info.samples==3 && info.maximum==1300 && info.peak==1300);
    assert(bins[0]==600 && bins[1]==NO_POINT && bins[2]==NO_POINT && bins[3]==1300);
    info=makeGraph(history,1,10000,10000,pcstats_units::TemperatureUnit::Celsius,bins,5);
    assert(bins[0]==100 && info.maximum==1000 && info.peak==600);
    info=makeGraph(history,0,10000,10000,pcstats_units::TemperatureUnit::Fahrenheit,bins,5);
    assert(info.minimum==320 && info.maximum==2660 && bins[0]==1400);
    s.valid=0; history.record(s,10000);
    info=makeGraph(history,0,10000,10000,pcstats_units::TemperatureUnit::Celsius,bins,5);
    assert(bins[4]==NO_POINT && info.samples==3);
    info=makeGraph(history,0,10000,500,pcstats_units::TemperatureUnit::Celsius,bins,5);
    assert(info.samples==0 && info.peak==NO_POINT);
    history.attach(buffer,32);
    s.valid=1; s.values[0]=420; history.record(s,0xffffff00u);
    info=makeGraph(history,0,0x100u,1000,pcstats_units::TemperatureUnit::Celsius,bins,5);
    assert(info.samples==1 && info.peak==420);
    std::puts("Pi graph binning passed");
}
