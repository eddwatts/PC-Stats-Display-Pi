#include <cassert>
#include <cstdio>
#include "../circle-app/usb_keyboard.h"
using namespace pcstats_pi;
int main(){
    UsbKeyboardInput input;
    auto* service=CDeviceNameService::Get();
    CUSBKeyboardDevice first,second;
    uint8_t key=0;
    input.poll(false,false,0);assert(!input.connected());
    service->keyboard=&first;input.poll(true,false,1);
    assert(input.connected()&&first.pressed&&first.ledUpdates==1);
    first.key("p");assert(!input.pop(key)); // no collection outside setup
    input.poll(false,true,2);
    first.key("A");first.key("!");first.key("\177");first.key("\t");
    first.key("\033[A");  // ignored: no partial escape sequence
    assert(input.pop(key)&&key=='A');assert(input.pop(key)&&key=='!');
    assert(input.pop(key)&&key==127);assert(input.pop(key)&&key==9);assert(!input.pop(key));
    first.key("x");input.poll(false,false,3);assert(!input.pop(key));
    input.poll(false,true,4);first.key("y");
    service->keyboard=nullptr;first.removeForTest();assert(!input.connected()&&!input.pop(key));
    service->keyboard=&second;input.poll(true,true,5);
    assert(input.connected()&&second.pressed);
    second.key("9");assert(input.pop(key)&&key=='9');
    second.leds=1;input.poll(false,true,260);assert(second.ledUpdates==2);
    for(unsigned i=0;i<200;++i)second.key("a");
    unsigned count=0;while(input.pop(key)){assert(key=='a');++count;}
    assert(count==127);
    std::puts("USB keyboard: attached, hot-plug, removal, bounded and gated text input passed");
}
