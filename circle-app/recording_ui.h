#pragma once
#include <lvgl/lvgl.h>
#include <circle/string.h>
#include "core/pi_model.h"
#include "core/pi_recording.h"
#include "core/pi_layout.h"

namespace pcstats_pi {
class RecordingUI {
public:
    enum class Request{None,Save,Flush};
private:
    RecordingSettings& current_;
    RecordingSettings draft_{};
    Model& model_;
    bool sd_;
    unsigned w_,h_,page_=0;
    bool compact_;unsigned perPage_=8;lv_obj_t* stats2_=nullptr;
    lv_obj_t *root_,*message_,*stats_,*pageText_,*mode_[4]{},*days_[6]{},*rows_[8]{},*rowText_[8]{};
    const lv_font_t *body_,*heading_;
    Request request_=Request::None;
    enum Op{Close,Mode,Days,Toggle,Prev,Next,Save,Flush,Clear};
    struct Action{RecordingUI* self;Op op;unsigned n;};
    Action actions_[24]{};
    unsigned actionCount_=0;
    void rect(lv_obj_t* o,int x,int y,int w,int h)const{
        lv_obj_set_align(o,LV_ALIGN_TOP_LEFT);
        lv_obj_set_pos(o,compact_?x:x*int(w_)/1920,compact_?y:y*int(h_)/1080);
        lv_obj_set_size(o,compact_?w:w*int(w_)/1920,compact_?h:h*int(h_)/1080);
    }
    static void set(lv_obj_t* o,const char* s){if(strcmp(lv_label_get_text(o),s))lv_label_set_text(o,s);}
    static void visible(lv_obj_t* o,bool b){if(b)lv_obj_remove_flag(o,LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);}
    static void checked(lv_obj_t* o,bool b){if(b)lv_obj_add_state(o,LV_STATE_CHECKED);else lv_obj_remove_state(o,LV_STATE_CHECKED);}
    lv_obj_t* panel(lv_obj_t* p,int x,int y,int w,int h,uint32_t bg){
        auto* o=lv_obj_create(p);lv_obj_remove_style_all(o);rect(o,x,y,w,h);
        lv_obj_set_style_bg_color(o,lv_color_hex(bg),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
        lv_obj_set_style_pad_all(o,0,0);lv_obj_set_style_radius(o,10,0);
        lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);return o;
    }
    lv_obj_t* label(lv_obj_t* p,const char* s,int x,int y,int w,int h,bool center=false,bool head=false){
        auto* o=lv_label_create(p);rect(o,x,y,w,h);
        lv_obj_set_style_text_font(o,head?heading_:body_,0);lv_obj_set_style_text_color(o,lv_color_hex(0xe2e8f0),0);
        lv_obj_set_style_text_align(o,center?LV_TEXT_ALIGN_CENTER:LV_TEXT_ALIGN_LEFT,0);
        lv_label_set_long_mode(o,LV_LABEL_LONG_DOT);lv_label_set_text(o,s);return o;
    }
    static void click(lv_event_t* e){auto* a=static_cast<Action*>(lv_event_get_user_data(e));if(a)a->self->act(a->op,a->n);}
    lv_obj_t* button(const char* s,int x,int y,int w,int h,Op op,unsigned n=0,lv_obj_t** text=nullptr){
        auto* o=panel(root_,x,y,w,h,0x233d55);
        lv_obj_set_style_bg_color(o,lv_color_hex(0x126b86),LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(o,lv_color_hex(0x2d5b78),LV_STATE_PRESSED);
        const int textH=compact_?smaller(h,22):36,pad=compact_?2:8;
        auto* l=label(o,s,pad,(h-textH)/2,w-2*pad,textH,true);if(text)*text=l;
        if(actionCount_<sizeof(actions_)/sizeof(actions_[0])){
            auto& a=actions_[actionCount_++];a={this,op,n};
            lv_obj_add_flag(o,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(o,click,LV_EVENT_CLICKED,&a);
        }
        return o;
    }
    void refresh(){
        for(unsigned i=0;i<4;++i)checked(mode_[i],unsigned(draft_.mode)==i);
        for(unsigned i=0;i<6;++i)checked(days_[i],draft_.days==kRetentionChoices[i]);
        const unsigned count=model_.hosts().count();
        CString s;s.Format("Detected computers: %u | Page %u / %u",count,page_+1,count?(count+perPage_-1)/perPage_:1);set(pageText_,s);
        for(unsigned i=0;i<perPage_;++i){
            const unsigned idx=page_*perPage_+i;visible(rows_[i],draft_.mode==RecordMode::Selected&&idx<count);
            if(idx>=count)continue;
            const auto& host=model_.hosts().at(idx);checked(rows_[i],draft_.contains(host.frame.id));
            s.Format("%s  |  %s",host.frame.name,host.frame.id+26);set(rowText_[i],s);
        }
    }
    void act(Op op,unsigned n){
        switch(op){
        case Close:visible(root_,false);break;
        case Mode:draft_.mode=RecordMode(n);refresh();break;
        case Days:draft_.days=kRetentionChoices[n];refresh();break;
        case Toggle:{
            unsigned idx=page_*perPage_+n;
            if(draft_.mode==RecordMode::Selected&&idx<model_.hosts().count()){
                if(!draft_.toggle(model_.hosts().at(idx).frame.id))message("Up to eight selected PCs. Deselect one first.");
                refresh();
            }break;
        }
        case Prev:if(page_)--page_;refresh();break;
        case Next:if((page_+1)*perPage_<model_.hosts().count())++page_;refresh();break;
        case Save:request_=Request::Save;break;
        case Flush:request_=Request::Flush;break;
        case Clear:memset(draft_.record,0,sizeof(draft_.record));refresh();break;
        }
    }
    void buildCompact(){
        const int w=int(w_),h=int(h_),m=5,g=4,bh=limit(h/10,28,46);
        root_=panel(lv_screen_active(),0,0,w,h,0x0a1422);
        button("Back",m,m,70,bh,Close);
        label(root_,"SD recording",80,m+4,w-90,bh-4,false,true);
        message_=label(root_,"",m,m+bh+4,w-2*m,22);
        const char* modes[]={"Off","Displayed PC","Selected PCs","All PCs"};
        const int bw=(w-2*m-3*g)/4,modeY=m+bh+29;
        for(unsigned i=0;i<4;++i)mode_[i]=button(modes[i],m+int(i)*(bw+g),modeY,bw,bh,Mode,i);
        const int dayW=(w-2*m-5*g)/6,dayY=modeY+bh+g;
        for(unsigned i=0;i<6;++i){CString s;s.Format("%ud",unsigned(kRetentionChoices[i]));days_[i]=button(s,m+int(i)*(dayW+g),dayY,dayW,bh,Days,i);}
        pageText_=label(root_,"",m,dayY+bh+g,w-2*m,20);
        const int start=dayY+bh+25,end=h-2*bh-43;
        const int columns=w>=480?2:1;
        const int nRows=limit((end-start)/34,1,4);
        perPage_=unsigned(nRows*columns);
        const int rh=(end-start)/nRows,cw=(w-2*m-(columns-1)*g)/columns;
        for(unsigned i=0;i<perPage_;++i)rows_[i]=button("",m+int(i%columns)*(cw+g),start+int(i/columns)*rh,cw,rh-g,Toggle,i,&rowText_[i]);
        const int pw=(w-2*m-2*g)/3;
        button("Previous",m,end,pw,bh,Prev);button("Next",m+pw+g,end,pw,bh,Next);
        button("Clear selected",m+2*(pw+g),end,pw,bh,Clear);
        const int half=(w-2*m-g)/2;
        button("Flush now",m,end+bh+g,half,bh,Flush);
        button("Save",m+half+g,end+bh+g,half,bh,Save);
        stats_=label(root_,"",m,h-36,w-2*m,17);
        stats2_=label(root_,"",m,h-19,w-2*m,17);
        visible(root_,false);
    }
public:
    RecordingUI(RecordingSettings& settings,Model& model,bool sd,unsigned width,unsigned height)
        :current_(settings),model_(model),sd_(sd),w_(width),h_(height),compact_(compactLayout(width,height)) {
        const bool full=w_>=1600&&h_>=900,mid=w_>=1152&&h_>=640;
        body_=full?&lv_font_montserrat_24:mid?&lv_font_montserrat_18:&lv_font_montserrat_12;
        heading_=full?&lv_font_montserrat_40:mid?&lv_font_montserrat_28:&lv_font_montserrat_16;
        if(compact_){
            body_=h_>=600?&lv_font_montserrat_16:&lv_font_montserrat_12;
            heading_=h_>=600?&lv_font_montserrat_18:&lv_font_montserrat_16;
            buildCompact();return;
        }
        root_=panel(lv_screen_active(),0,0,1920,1080,0x0a1422);
        button("Back",24,22,150,68,Close);
        label(root_,"SD recording",195,24,1300,65,false,true);
        message_=label(root_,"",24,99,1872,44);
        label(root_,"Record computers",24,164,1872,40);
        const char* names[]={"Off","Displayed PC","Selected PCs","All PCs"};
        for(unsigned i=0;i<4;++i)mode_[i]=button(names[i],24+i*472,209,454,66,Mode,i);
        label(root_,"Keep dated recordings (UTC days)",24,302,1872,40);
        for(unsigned i=0;i<6;++i){CString s;s.Format("%u days",unsigned(kRetentionChoices[i]));days_[i]=button(s,24+i*314,347,296,66,Days,i);}
        pageText_=label(root_,"",24,442,1872,40);
        for(unsigned i=0;i<8;++i)rows_[i]=button("",24+(i%2)*944,496+(i/2)*77,924,63,Toggle,i,&rowText_[i]);
        button("Previous",24,819,255,64,Prev);button("Next",295,819,255,64,Next);
        button("Clear selected",567,819,392,64,Clear);
        button("Flush now",978,819,420,64,Flush);button("Save recording settings",1414,819,482,64,Save);
        stats_=label(root_,"",24,917,1872,46);
        label(root_,"Live graphs remain in RAM. SD files are exported separately as CSV.",24,978,1872,40);
        visible(root_,false);
    }
    void open(){draft_=current_;page_=0;message(sd_?"Save applies now. Dated records outside the retention window will be removed.":"SD unavailable; recording disabled.");refresh();visible(root_,true);}
    static void openCallback(void* ctx){static_cast<RecordingUI*>(ctx)->open();}
    bool opened()const{return !lv_obj_has_flag(root_,LV_OBJ_FLAG_HIDDEN);}
    void message(const char* s){set(message_,s);}
    RecordingSettings candidate()const{return draft_;}
    Request take(){const auto r=request_;request_=Request::None;return r;}
    void update(unsigned queued,uint32_t saved,uint32_t dropped,uint32_t errors,uint32_t removed,bool clockValid){
        if(!opened())return;
        refresh();
        CString line;
        if(compact_){
            line.Format("SD %s | Buffer %u | Saved %u",sd_?"ready":"off",queued,saved);set(stats_,line);
            line.Format("Drops %u | Errors %u | Expired %u | NTP %s",dropped,errors,removed,clockValid?"OK":"wait");set(stats2_,line);return;
        }
        line.Format("SD: %s | Buffered: %u | Saved: %u | Dropped: %u | Errors: %u | Expired: %u | NTP: %s",
            sd_?"ready":"unavailable",queued,saved,dropped,errors,removed,clockValid?"synced":"waiting");
        set(stats_,line);
    }
};
}
