#include <cassert>
#include <cstdio>
#include "../circle-app/touch_input.h"
using namespace pcstats_pi;
static void near(TouchPoint p,int x,int y){assert(absTouch(p.x-x)<=1&&absTouch(p.y-y)<=1);}
int main(){
    TouchCalibration c;
    TouchPoint points[4]={{3000,3000},{27000,3000},{27000,27000},{3000,27000}};
    assert(fitTouch(points,800,480,c)&&!c.swapped);
    near(c.map(points[0]),80,48);near(c.map(points[2]),719,431);
    near(c.map({15000,15000}),399,239);near(c.map({0,30000}),0,479);
    // Rotated / inverted axes.
    TouchPoint rotated[4]={{3000,27000},{3000,3000},{27000,3000},{27000,27000}};
    assert(fitTouch(rotated,800,480,c)&&c.swapped);
    near(c.map(rotated[0]),80,48);near(c.map(rotated[2]),719,431);
    TouchPoint invalid[4]={{0,0},{100,100},{200,200},{300,300}};
    assert(!fitTouch(invalid,800,480,c));
    uint8_t bytes[kTouchBytes];encodeTouch(c,99,bytes);uint32_t gen=0;TouchCalibration d;
    assert(decodeTouch(bytes,d,gen)&&gen==99&&d.swapped);bytes[21]^=1;assert(!decodeTouch(bytes,d,gen));
    TouchStore store(true);assert(store.save(c));fakeSdFailWrite=true;
    assert(!store.save(c));fakeSdFailWrite=false;
    TouchStore reload(true);assert(reload.load(d)&&d.width==800);
    fakeSdFiles.clear();
    CScreenDevice screen;
    TouchInput input(screen,true);
    CTouchScreenDevice device,other;
    auto* service=CDeviceNameService::Get();service->touch=&device;
    input.poll(true,0);assert(input.connected()&&input.opened()&&device.display);
    uint32_t tick=100;
    for(const auto& p:points){
        // Secondary finger must not advance the wizard.
        device.emit(TouchScreenEventFingerDown,1,20,20);
        device.emit(TouchScreenEventFingerUp,1,0,0);
        device.emit(TouchScreenEventFingerDown,0,p.x,p.y);
        device.emit(TouchScreenEventFingerUp,0,0,0);
        input.poll(false,tick);tick+=100;
    }
    assert(!input.opened()&&device.updates>0);
    assert(!fakeSdFiles.empty());
    device.emit(TouchScreenEventFingerDown,0,15000,15000);
    device.emit(TouchScreenEventFingerUp,0,0,0);
    input.poll(false,tick);
    lv_indev_data_t out{};
    testIndev.read(&testIndev,&out);
    assert(out.state==LV_INDEV_STATE_PRESSED&&out.continue_reading);
    near({out.point.x,out.point.y},959,539);
    testIndev.read(&testIndev,&out);assert(out.state==LV_INDEV_STATE_RELEASED&&!out.continue_reading);
    device.removeForTest();service->touch=nullptr;input.poll(true,tick+1);assert(!input.connected());
    testIndev.read(&testIndev,&out);assert(out.state==LV_INDEV_STATE_RELEASED);
    service->touch=&other;input.poll(true,tick+2);assert(input.connected()&&!input.opened());
    for(unsigned i=0;i<100;++i)other.emit(TouchScreenEventFingerDown,0,5000,5000);
    input.poll(false,tick+100);testIndev.read(&testIndev,&out);assert(out.state==LV_INDEV_STATE_RELEASED);
    input.open();assert(input.opened());input.poll(false,tick+61000);assert(!input.opened());
    std::puts("Touch: four-point fitting, axis swap/inversion, CRC save, fast taps, removal, reconnect, overflow and timeout passed");
}
