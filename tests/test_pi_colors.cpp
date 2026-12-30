#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "pi_colors.h"
using namespace pcstats_pi;
int main(){
    pad_telemetry::Identity cpu{},gpu{};
    cpu.vendor=pad_telemetry::Amd; gpu.vendor=pad_telemetry::Nvidia;
    for(unsigned i:{0u,1u,4u})assert(metricColor(i,cpu,gpu)==0xF06464);
    for(unsigned i:{2u,3u,5u})assert(metricColor(i,cpu,gpu)==0x76CF45);
    cpu.vendor=pad_telemetry::Intel; assert(metricColor(0,cpu,gpu)==0x409CFF);
    cpu.vendor=gpu.vendor=pad_telemetry::Unknown;
    strcpy(cpu.name,"Qualcomm Snapdragon X Elite");strcpy(gpu.name,"ADRENO GPU");
    assert(metricColor(4,cpu,gpu)==0xE4B84D&&metricColor(5,cpu,gpu)==0xE4B84D);
    assert(metricColor(6,cpu,gpu)==0xF59E0B);
    strcpy(gpu.name,"unknown graphics"); assert(metricColor(2,cpu,gpu)==0x8797AA);
    gpu.vendor=pad_telemetry::Intel;assert(metricColor(3,cpu,gpu)==0x409CFF);
    std::puts("CPU, GPU, RAM and VRAM vendor palette passed");
}
