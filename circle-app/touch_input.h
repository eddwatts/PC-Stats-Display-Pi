#pragma once
#include <circle/input/touchscreen.h>
#include <circle/devicenameservice.h>
#include <circle/spinlock.h>
#include <circle/screen.h>
#include <circle/string.h>
#include <lvgl/lvgl.h>
#include "core/pi_touch.h"
#include "settings_store.h"

namespace pcstats_pi {
class TouchStore {
    bool mounted_;int slot_=-1;uint32_t generation_=0;
    static const char* path(unsigned i){return i?"SD:/pcstats-touch1.cfg":"SD:/pcstats-touch0.cfg";}
public:
    explicit TouchStore(bool mounted):mounted_(mounted){}
    bool load(TouchCalibration& value){
        if(!mounted_)return false;
        for(unsigned i=0;i<2;++i){uint8_t p[kTouchBytes];TouchCalibration c;uint32_t g;
            if(SettingsStore::read(path(i),p,sizeof(p))&&decodeTouch(p,c,g)&&(slot_<0||generationNewer(g,generation_))){
                slot_=int(i);generation_=g;value=c;
            }}
        return slot_>=0;
    }
    bool save(const TouchCalibration& c){
        if(!mounted_||!c.valid())return false;
        unsigned next=slot_==0?1:0;uint8_t p[kTouchBytes],verify[kTouchBytes];encodeTouch(c,generation_+1,p);
        if(!SettingsStore::write(path(next),p,sizeof(p))||!SettingsStore::read(path(next),verify,sizeof(verify))||memcmp(p,verify,sizeof(p)))return false;
        slot_=int(next);++generation_;return true;
    }
};
class TouchInput {
    CScreenDevice& screen_;
    TouchStore store_;
    TouchCalibration cal_{};
    unsigned w_,h_;
    CTouchScreenDevice* device_=nullptr;
    CSpinLock lock_{IRQ_LEVEL};
    struct Event{TTouchScreenEvent kind;TouchPoint pos;};
    static constexpr unsigned QueueSize=64;
    Event raw_[QueueSize]{};
    unsigned rr_=0,rw_=0;
    bool overflow_=false,removed_=false,searched_=false;
    Event events_[QueueSize]{};
    unsigned er_=0,ew_=0;
    TouchPoint last_{};
    bool pressed_=false,contact_=false,wizard_=false,calDown_=false,dirty_=false;
    uint32_t lastSearch_=0,lastPoll_=0,wizardStart_=0,now_=0;
    unsigned step_=0;
    TouchPoint points_[4]{},sample_{};
    lv_indev_t* indev_=nullptr;
    lv_obj_t *overlay_=nullptr,*title_=nullptr,*info_=nullptr,*target_=nullptr,*state_=nullptr;
    static TouchInput*& instance(){static TouchInput* p=nullptr;return p;}
    static void incoming(TTouchScreenEvent kind,unsigned id,unsigned x,unsigned y){
        auto* self=instance();if(!self||id!=0||x>0xFFFFFF||y>0xFFFFFF)return;
        if(kind!=TouchScreenEventFingerDown&&kind!=TouchScreenEventFingerUp&&kind!=TouchScreenEventFingerMove)return;
        self->lock_.Acquire();
        unsigned next=(self->rw_+1)%QueueSize;
        if(next==self->rr_)self->overflow_=true;
        else {self->raw_[self->rw_]={kind,{int32_t(x),int32_t(y)}};self->rw_=next;}
        self->lock_.Release();
    }
    static void removed(CDevice* device,void* ctx){
        auto* self=static_cast<TouchInput*>(ctx);
        self->lock_.Acquire();
        if(device==self->device_){self->device_=nullptr;self->removed_=true;self->rr_=self->rw_=0;}
        self->lock_.Release();
    }
    bool popRaw(Event& e){
        lock_.Acquire();if(rr_==rw_){lock_.Release();return false;}
        e=raw_[rr_];rr_=(rr_+1)%QueueSize;lock_.Release();return true;
    }
    void resetPointer(){
        er_=ew_=0;pressed_=contact_=false;lv_indev_reset(indev_,nullptr);
    }
    static void read(lv_indev_t*,lv_indev_data_t* d){
        auto* self=instance();if(!self)return;
        if(self->er_!=self->ew_){
            auto& e=self->events_[self->er_];self->er_=(self->er_+1)%QueueSize;
            if(e.kind!=TouchScreenEventFingerUp)self->last_=e.pos;
            self->pressed_=e.kind!=TouchScreenEventFingerUp;
        }
        d->state=self->pressed_?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
        d->point.x=self->last_.x;d->point.y=self->last_.y;
        d->continue_reading=self->er_!=self->ew_;
    }
    static void rect(lv_obj_t* o,int x,int y,int w,int h){
        lv_obj_set_align(o,LV_ALIGN_TOP_LEFT);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    }
    static lv_obj_t* label(lv_obj_t* parent,const char* text,int x,int y,int w,int h,bool large=false){
        auto* o=lv_label_create(parent);rect(o,x,y,w,h);lv_label_set_text(o,text);
        lv_obj_set_style_text_font(o,large?&lv_font_montserrat_18:&lv_font_montserrat_12,0);
        lv_obj_set_style_text_color(o,lv_color_hex(0xe2e8f0),0);lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);
        return o;
    }
    static void cancelClick(lv_event_t* e){static_cast<TouchInput*>(lv_event_get_user_data(e))->cancel();}
    void target(){
        const int size=limit(int(smaller(w_,h_))/12,20,48);
        int x=int(w_/10),y=int(h_/10);
        if(step_==1||step_==2)x=int(w_-1-w_/10);
        if(step_==2||step_==3)y=int(h_-1-h_/10);
        rect(target_,x-size/2,y-size/2,size,size);
        CString t;t.Format("Touch calibration: %u / 4",step_+1);
        lv_label_set_text(title_,t);
    }
    void start(){
        resetPointer();wizard_=true;calDown_=false;step_=0;wizardStart_=now_;
        lv_obj_remove_flag(overlay_,LV_OBJ_FLAG_HIDDEN);lv_obj_move_foreground(overlay_);
        lv_label_set_text(info_,"Tap and release each target. Use one finger.");
        target();
    }
    void cancel(){
        wizard_=calDown_=false;resetPointer();lv_obj_add_flag(overlay_,LV_OBJ_FLAG_HIDDEN);
    }
    void handle(Event e){
        if(wizard_){
            if(e.kind==TouchScreenEventFingerDown){calDown_=true;sample_=e.pos;}
            else if(e.kind==TouchScreenEventFingerUp&&calDown_){
                calDown_=false;points_[step_++]=sample_;
                if(step_==4){
                    TouchCalibration candidate;
                    if(fitTouch(points_,w_,h_,candidate)){
                        cal_=candidate;dirty_=true;cancel();
                    }else{
                        step_=0;lv_label_set_text(info_,"Invalid taps. Try all four corners again.");target();
                    }
                }else target();
                wizardStart_=now_;
            }
            return;
        }
        if(e.kind==TouchScreenEventFingerDown)contact_=true;
        else if(!contact_)return; // never start with a move
        if(e.kind==TouchScreenEventFingerUp)contact_=false;
        if(cal_.valid()&&cal_.width==w_&&cal_.height==h_)e.pos=cal_.map(e.pos);
        else if(e.kind!=TouchScreenEventFingerUp&&(e.pos.x>=int(w_)||e.pos.y>=int(h_))){
            start();return; // unknown USB raw range; calibrate before dispatching
        }
        const unsigned next=(ew_+1)%QueueSize;
        if(next==er_){resetPointer();return;}
        events_[ew_]=e;ew_=next;
    }
public:
    explicit TouchInput(CScreenDevice& screen,bool sd):screen_(screen),store_(sd),w_(screen.GetWidth()),h_(screen.GetHeight()){
        instance()=this;store_.load(cal_);
        indev_=lv_indev_create();lv_indev_set_type(indev_,LV_INDEV_TYPE_POINTER);lv_indev_set_read_cb(indev_,read);
        overlay_=lv_obj_create(lv_screen_active());lv_obj_remove_style_all(overlay_);rect(overlay_,0,0,w_,h_);
        lv_obj_set_style_bg_color(overlay_,lv_color_hex(0x0a1422),0);lv_obj_set_style_bg_opa(overlay_,LV_OPA_COVER,0);
        lv_obj_set_style_pad_all(overlay_,0,0);lv_obj_remove_flag(overlay_,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(overlay_,LV_OBJ_FLAG_CLICKABLE);
        title_=label(overlay_,"Touch calibration",8,int(h_/2)-55,int(w_)-16,28,true);
        info_=label(overlay_,"Tap the target",8,int(h_/2)-22,int(w_)-16,34);
        state_=label(overlay_,"",8,int(h_/2)+14,int(w_)-16,22);
        // Mouse remains available. A cancel or a timeout retains old calibration.
        auto* skip=lv_obj_create(overlay_);lv_obj_remove_style_all(skip);
        rect(skip,int(w_/2)-78,int(h_/2)+42,156,38);
        lv_obj_set_style_bg_color(skip,lv_color_hex(0x233d55),0);lv_obj_set_style_bg_opa(skip,LV_OPA_COVER,0);
        lv_obj_set_style_pad_all(skip,0,0);lv_obj_remove_flag(skip,LV_OBJ_FLAG_SCROLLABLE);
        label(skip,"Cancel (mouse)",0,9,156,22,true);
        lv_obj_add_flag(skip,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(skip,cancelClick,LV_EVENT_CLICKED,this);
        target_=lv_obj_create(overlay_);lv_obj_remove_style_all(target_);
        lv_obj_set_style_bg_color(target_,lv_color_hex(0x38bdf8),0);lv_obj_set_style_bg_opa(target_,LV_OPA_COVER,0);
        lv_obj_set_style_radius(target_,64,0);
        lv_obj_add_flag(overlay_,LV_OBJ_FLAG_HIDDEN);
    }
    static void openCallback(void* ctx){static_cast<TouchInput*>(ctx)->open();}
    void open(){
        start();if(!device_)lv_label_set_text(info_,"Connect a supported touchscreen, or cancel.");
    }
    bool opened()const{return wizard_;}
    bool connected()const{return device_!=nullptr;}
    // Main-loop only; USB callbacks enqueue coordinates and release events.
    void poll(bool plugAndPlay,uint32_t now){
        now_=now;
        lock_.Acquire();const bool reset=removed_||overflow_,gone=removed_;removed_=overflow_=false;
        if(reset)rr_=rw_=0;
        lock_.Release();
        if(reset){resetPointer();calDown_=false;if(gone){searched_=false;if(wizard_)cancel();}}
        if(!device_&&(!searched_||plugAndPlay||uint32_t(now-lastSearch_)>=1000)){
            searched_=true;lastSearch_=now;
            auto* found=static_cast<CTouchScreenDevice*>(CDeviceNameService::Get()->GetDevice("touch1",FALSE));
            if(found){
                device_=found;device_->Setup(screen_.GetFrameBuffer());
                device_->RegisterRemovedHandler(removed,this);device_->RegisterEventHandler(incoming);
                if(!cal_.valid()||cal_.width!=w_||cal_.height!=h_)start();
            }
        }
        if(device_&&uint32_t(now-lastPoll_)>=16){lastPoll_=now;device_->Update();}
        Event e;for(unsigned i=0;i<QueueSize&&popRaw(e);++i)handle(e);
        if(wizard_&&uint32_t(now-wizardStart_)>=60000)cancel();
        if(wizard_){const char* state=device_?"Touchscreen detected":"No touchscreen detected";if(strcmp(lv_label_get_text(state_),state))lv_label_set_text(state_,state);}
        if(dirty_){dirty_=false;store_.save(cal_);} // main task only, never USB IRQ
    }
};
}
