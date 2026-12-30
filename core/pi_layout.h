#pragma once
#include <stdint.h>
namespace pcstats_pi {
// Large landscape displays keep the proven 1080p layout. Compact layouts
// operate in framebuffer pixels, never stretch the original dashboard.
inline bool compactLayout(unsigned w,unsigned h) {
    return w<1440||h<810||uint64_t(w)*10<uint64_t(h)*15||uint64_t(w)>uint64_t(h)*2;
}
inline int smaller(int a,int b){return a<b?a:b;}
inline int larger(int a,int b){return a>b?a:b;}
inline int limit(int v,int low,int high){return v<low?low:v>high?high:v;}
}
