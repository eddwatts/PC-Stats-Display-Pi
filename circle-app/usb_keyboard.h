#pragma once
#include <circle/devicenameservice.h>
#include <circle/usb/usbkeyboard.h>
#include <circle/spinlock.h>
#include <stdint.h>
#include <string.h>

namespace pcstats_pi {
// Circle's LVGL adapter registers a pointer device only. Use the cooked USB
// keyboard separately. The USB/IRQ callback never touches LVGL or storage.
class UsbKeyboardInput {
    CSpinLock lock_{IRQ_LEVEL};
    CUSBKeyboardDevice* device_=nullptr;
    bool enabled_=false,searched_=false;
    uint32_t lastSearch_=0,lastLed_=0;
    uint8_t ledState_=0;
    uint8_t queue_[128]{};
    unsigned read_=0,write_=0;
    static UsbKeyboardInput*& instance(){static UsbKeyboardInput* input=nullptr;return input;}
    void clearLocked(){
        memset(queue_,0,sizeof(queue_));read_=write_=0;
    }
    static void pressed(const char* text){
        UsbKeyboardInput* self=instance();
        if(!self||!text||!text[0]||text[1])return;
        const uint8_t code=uint8_t(text[0]);
        if(!(code>=32&&code<=126)&&code!=8&&code!=9&&code!=10&&code!=13&&code!=127)return;
        self->lock_.Acquire();
        const unsigned next=(self->write_+1)%sizeof(self->queue_);
        if(self->enabled_&&next!=self->read_){self->queue_[self->write_]=code;self->write_=next;}
        self->lock_.Release();
    }
    static void removed(CDevice* device,void* context){
        auto* self=static_cast<UsbKeyboardInput*>(context);
        if(!self)return;
        self->lock_.Acquire();
        if(device==self->device_){self->device_=nullptr;self->searched_=false;self->clearLocked();}
        self->lock_.Release();
    }
public:
    UsbKeyboardInput(){instance()=this;}
    UsbKeyboardInput(const UsbKeyboardInput&)=delete;
    UsbKeyboardInput& operator=(const UsbKeyboardInput&)=delete;
    // Call only on the main loop, after USB's UpdatePlugAndPlay. Discover
    // already attached and later hot-plugged keyboards. PnP destruction runs
    // on this loop; the registered removal handler resets the old pointer.
    void poll(bool plugAndPlayUpdated,bool inputOpen,uint32_t now){
        lock_.Acquire();
        if(enabled_!=inputOpen){enabled_=inputOpen;clearLocked();}
        lock_.Release();
        if(!device_&&(!searched_||plugAndPlayUpdated||uint32_t(now-lastSearch_)>=1000)){
            searched_=true;lastSearch_=now;
            auto* found=static_cast<CUSBKeyboardDevice*>(CDeviceNameService::Get()->GetDevice("ukbd1",FALSE));
            if(found){
                device_=found;device_->RegisterRemovedHandler(removed,this);
                device_->RegisterKeyPressedHandler(pressed);
                ledState_=device_->GetLEDStatus();device_->UpdateLEDs();lastLed_=now;
            }
        }
        if(device_&&uint32_t(now-lastLed_)>=250){
            lastLed_=now;const uint8_t current=device_->GetLEDStatus();
            if(current!=ledState_){ledState_=current;device_->UpdateLEDs();}
        }
    }
    bool connected()const{return device_!=nullptr;}
    bool pop(uint8_t& code){
        lock_.Acquire();
        if(read_==write_){lock_.Release();return false;}
        code=queue_[read_];queue_[read_]=0;read_=(read_+1)%sizeof(queue_);
        lock_.Release();return true;
    }
};
}
