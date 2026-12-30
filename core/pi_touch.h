#pragma once
#include "pi_settings.h"
#include "pi_layout.h"
namespace pcstats_pi {
struct TouchPoint { int32_t x=0,y=0; };
struct TouchCalibration {
    uint32_t width=0,height=0;
    bool swapped=false;
    int32_t left=0,right=0,top=0,bottom=0;
    bool valid()const{
        const int64_t dx=int64_t(right)-left,dy=int64_t(bottom)-top;
        return width>=240&&height>=240&&width<=8192&&height<=8192&&
            left>=0&&right>=0&&top>=0&&bottom>=0&&left<=0xFFFFFF&&right<=0xFFFFFF&&top<=0xFFFFFF&&bottom<=0xFFFFFF&&
            (dx>=20||dx<=-20)&&(dy>=20||dy<=-20);
    }
    static int32_t mapAxis(int32_t v,int32_t a,int32_t b,uint32_t n){
        const int64_t margin=n/10;
        int64_t value=margin+(int64_t(v)-a)*(int64_t(n)-1-2*margin)/(int64_t(b)-a);
        return int32_t(value<0?0:value>=n?n-1:value);
    }
    TouchPoint map(TouchPoint p)const{
        if(!valid())return p;
        if(swapped){auto t=p.x;p.x=p.y;p.y=t;}
        return {mapAxis(p.x,left,right,width),mapAxis(p.y,top,bottom,height)};
    }
};
inline int64_t absTouch(int64_t v){return v<0?-v:v;}
inline int32_t meanTouch(int32_t a,int32_t b){return int32_t((int64_t(a)+b)/2);}
// Four touches at 10% inset corners: TL, TR, BR, BL. Accept rotation and
// inversion, but refuse diagonal/skewed/degenerate taps rather than guessing.
inline bool fitTouch(const TouchPoint (&raw)[4],unsigned w,unsigned h,TouchCalibration& out){
    for(const auto& p:raw)if(p.x<0||p.y<0||p.x>0xFFFFFF||p.y>0xFFFFFF)return false;
    const int64_t dx=int64_t(raw[1].x)+raw[2].x-raw[0].x-raw[3].x;
    const int64_t dy=int64_t(raw[1].y)+raw[2].y-raw[0].y-raw[3].y;
    const bool swap=absTouch(dy)>absTouch(dx);
    TouchPoint p[4];for(unsigned i=0;i<4;++i)p[i]=swap?TouchPoint{raw[i].y,raw[i].x}:raw[i];
    TouchCalibration c;c.width=w;c.height=h;c.swapped=swap;
    c.left=meanTouch(p[0].x,p[3].x);c.right=meanTouch(p[1].x,p[2].x);
    c.top=meanTouch(p[0].y,p[1].y);c.bottom=meanTouch(p[2].y,p[3].y);
    if(!c.valid())return false;
    const int64_t sx=absTouch(int64_t(c.right)-c.left),sy=absTouch(int64_t(c.bottom)-c.top);
    if(absTouch(int64_t(p[0].x)-p[3].x)*4>sx||absTouch(int64_t(p[1].x)-p[2].x)*4>sx||
       absTouch(int64_t(p[0].y)-p[1].y)*4>sy||absTouch(int64_t(p[2].y)-p[3].y)*4>sy)return false;
    out=c;return true;
}
constexpr unsigned kTouchBytes=40;
inline void encodeTouch(const TouchCalibration& c,uint32_t gen,uint8_t (&p)[kTouchBytes]){
    memset(p,0,sizeof(p));memcpy(p,"PTS6",4);write32(p+4,gen);p[8]=c.swapped;
    write32(p+12,c.width);write32(p+16,c.height);write32(p+20,uint32_t(c.left));write32(p+24,uint32_t(c.right));
    write32(p+28,uint32_t(c.top));write32(p+32,uint32_t(c.bottom));write32(p+36,crc(p,36));
}
inline bool decodeTouch(const uint8_t (&p)[kTouchBytes],TouchCalibration& c,uint32_t& gen){
    if(memcmp(p,"PTS6",4)||p[8]>1||p[9]||p[10]||p[11]||read32(p+36)!=crc(p,36))return false;
    TouchCalibration t;t.swapped=p[8]!=0;t.width=read32(p+12);t.height=read32(p+16);
    t.left=int32_t(read32(p+20));t.right=int32_t(read32(p+24));t.top=int32_t(read32(p+28));t.bottom=int32_t(read32(p+32));
    if(!t.valid())return false;
    c=t;gen=read32(p+4);return true;
}
}
