#pragma once
#include <lvgl/lvgl.h>
#include <circle/string.h>
#include "core/pi_settings.h"
#include "core/pi_web.h"
#include "core/pi_layout.h"

namespace pcstats_pi {
class NetworkUI {
public:
    enum class Request { None, Scan, Save, SaveWeb };
private:
    Settings& current_;
    const ScanList& list_;
    WebSettings fallbackWeb_,&web_;
    lv_obj_t *networkPanel_=nullptr,*webPanel_=nullptr,*webPassword_=nullptr,*webStatus_=nullptr,*webAddress_=nullptr,*webOn_=nullptr,*webOff_=nullptr;
    bool webEnabled_=false;
    unsigned w_,h_;
    bool compact_;
    unsigned scanRows_=6;
    lv_obj_t *scanPanel_=nullptr,*keyValue_=nullptr;
    bool keyboardOpen_=false;
    lv_obj_t *root_,*status_,*scanStatus_,*ssid_,*password_,*country_,*keyboard_,*typingLabel_,*keyboardState_,*shiftButton_,*shiftLabel_,*modeButtons_[3],*authButtons_[2];
    lv_obj_t *apRows_[6]{},*apText_[6]{};
    unsigned page_=0;
    lv_obj_t* active_=nullptr;
    bool shifted_=false;
    struct Key {char normal,upper;lv_obj_t* label;};
    Key keys_[48]{};
    unsigned keyCount_=0;
    NetMode mode_;
    Security security_=Security::WPA2;
    Request request_=Request::None;
    const lv_font_t *body_,*heading_;
    enum Op { Close,Mode,Auth,Scan,Choose,Prev,Next,Save,Forget,EditSSID,EditPassword,EditCountry,KeyChar,Shift,Space,Erase,ClearField,NextField,OpenWeb,CloseWeb,WebEnable,EditWebPassword,SaveWeb,DoneKeyboard,CloseScan };
    struct Binding { NetworkUI* self; Op op; unsigned index; };
    Binding bindings_[128]{};
    unsigned bindingCount_=0;
    static lv_color_t c(unsigned n){return lv_color_hex(n);}
    void rect(lv_obj_t* o,int x,int y,int width,int height) {
        lv_obj_set_align(o,LV_ALIGN_TOP_LEFT);
        lv_obj_set_pos(o,compact_?x:x*int(w_)/1920,compact_?y:y*int(h_)/1080);
        lv_obj_set_size(o,compact_?width:width*int(w_)/1920,compact_?height:height*int(h_)/1080);
    }
    static void set(lv_obj_t* o,const char* text) {
        if(strcmp(lv_label_get_text(o),text)) lv_label_set_text(o,text);
    }
    static void show(lv_obj_t* o,bool yes) {
        if(yes) lv_obj_remove_flag(o,LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);
    }
    static void selected(lv_obj_t* o,bool yes) {
        if(yes) lv_obj_add_state(o,LV_STATE_CHECKED); else lv_obj_remove_state(o,LV_STATE_CHECKED);
    }
    lv_obj_t* panel(lv_obj_t* parent,int x,int y,int width,int height,unsigned color) {
        auto* o=lv_obj_create(parent);
        lv_obj_remove_style_all(o);
        rect(o,x,y,width,height);
        lv_obj_set_style_bg_color(o,c(color),0); lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
        lv_obj_set_style_radius(o,10,0); lv_obj_set_style_pad_all(o,0,0);
        lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);
        return o;
    }
    lv_obj_t* label(lv_obj_t* p,const char* text,int x,int y,int width,int height,bool center=false,bool big=false) {
        auto* o=lv_label_create(p);
        rect(o,x,y,width,height);
        lv_obj_set_style_text_font(o,big?heading_:body_,0);
        lv_obj_set_style_text_color(o,c(0xe2e8f0),0);
        lv_obj_set_style_text_align(o,center?LV_TEXT_ALIGN_CENTER:LV_TEXT_ALIGN_LEFT,0);
        lv_label_set_long_mode(o,LV_LABEL_LONG_DOT); lv_label_set_text(o,text);
        return o;
    }
    static void event(lv_event_t* e) {
        auto* b=static_cast<Binding*>(lv_event_get_user_data(e));
        if(b) b->self->action(b->op,b->index);
    }
    void bind(lv_obj_t* o,Op op,unsigned index=0) {
        if(bindingCount_>=sizeof(bindings_)/sizeof(bindings_[0])) return;
        auto& b=bindings_[bindingCount_++]; b={this,op,index};
        lv_obj_add_flag(o,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(o,event,LV_EVENT_CLICKED,&b);
    }
    lv_obj_t* buttonOn(lv_obj_t* parent,const char* text,int x,int y,int width,int height,Op op,unsigned index=0,lv_obj_t** out=nullptr) {
        auto* o=panel(parent,x,y,width,height,0x233d55);
        lv_obj_set_style_bg_color(o,c(0x126b86),LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(o,c(0x2d5b78),LV_STATE_PRESSED);
        const int textH=compact_?smaller(height,22):36;
        const int pad=compact_?2:6;
        auto* l=label(o,text,pad,(height-textH)/2,width-2*pad,textH,true);
        if(out)*out=l;
        bind(o,op,index); return o;
    }
    lv_obj_t* button(const char* text,int x,int y,int width,int height,Op op,unsigned index=0,lv_obj_t** out=nullptr) {
        return buttonOn(networkPanel_,text,x,y,width,height,op,index,out);
    }
    void focus(lv_obj_t* field) {
        active_=field;
        lv_obj_t* fields[]={country_,ssid_,password_,webPassword_};
        for(auto* o:fields) {
            if(!o)continue;
            lv_obj_set_style_border_color(o,c(o==active_?0x38BDF8:0x3A526A),0);
            lv_obj_set_style_border_width(o,o==active_?3:1,0);
        }
        if(compact_){
            set(typingLabel_,active_==webPassword_?"Web password":active_==password_?"Wi-Fi password":active_==country_?"Country code":"SSID");
            updateKeyValue();return;
        }
        set(typingLabel_,active_==webPassword_?"Typing into: Web password (masked)":active_==password_?"Typing into: Wi-Fi password (masked)":active_==country_?"Typing into: Country code":"Typing into: SSID");
    }
    void updateKeyValue(){
        if(!keyValue_||!active_)return;
        const char* p=lv_textarea_get_text(active_);
        if(active_==password_||active_==webPassword_){char b[65];size_t n=strlen(p);if(n>64)n=64;memset(b,'*',n);b[n]=0;set(keyValue_,n?b:"(blank)");}
        else set(keyValue_,p[0]?p:"(blank)");
    }
    void openKeyboard(){
        if(!compact_)return;
        keyboardOpen_=true;show(networkPanel_,false);show(webPanel_,false);show(scanPanel_,false);
        show(keyboard_,true);updateKeyValue();
    }
    void doneKeyboard(){
        if(!compact_)return;
        keyboardOpen_=false;show(keyboard_,false);show(webPanel_,active_==webPassword_);show(networkPanel_,active_!=webPassword_);
    }
    void nextField(){if(active_==webPassword_)return;focus(active_==country_?ssid_:active_==ssid_?password_:country_);}
    void updateKeys() {
        for(unsigned i=0;i<keyCount_;++i) {
            char text[2]={shifted_?keys_[i].upper:keys_[i].normal,0};
            set(keys_[i].label,text);
        }
        selected(shiftButton_,shifted_);
        set(shiftLabel_,shifted_?(compact_?"abc":"Lowercase"):"Shift");
    }
    void keyRow(const char* normal,const char* upper,int x,int y,int step,int width) {
        for(unsigned i=0;normal[i]&&upper[i]&&keyCount_<sizeof(keys_)/sizeof(keys_[0]);++i) {
            char text[2]={normal[i],0};
            auto& key=keys_[keyCount_];
            key.normal=normal[i];key.upper=upper[i];
            buttonOn(keyboard_,text,x+int(i)*step,y,width,compact_?keyHeight_:65,KeyChar,keyCount_,&key.label);
            ++keyCount_;
        }
    }
    int keyHeight_=0;
    void buildKeyboard() {
        // All keys use plain LVGL objects, explicit top-left alignment,
        // and parent-relative coordinates. No default keyboard alignment.
        keyboard_=panel(root_,24,696,1872,358,0x111f30);
        keyRow("1234567890-=","!@#$%^&*()_+",8,4,132,124);
        buttonOn(keyboard_,"Backspace",1592,4,272,65,Erase);
        keyRow("qwertyuiop[]\\","QWERTYUIOP{}|",8,75,143,135);
        keyRow("asdfghjkl;'`","ASDFGHJKL:\"~",70,146,143,135);
        shiftButton_=buttonOn(keyboard_,"Shift",8,217,180,65,Shift,0,&shiftLabel_);
        keyRow("zxcvbnm,./","ZXCVBNM<>?",198,217,164,156);
        buttonOn(keyboard_,"Next field",8,288,402,65,NextField);
        buttonOn(keyboard_,"Space",420,288,994,65,Space);
        buttonOn(keyboard_,"Clear field",1424,288,440,65,ClearField);
    }
    lv_obj_t* field(int x,int y,int width,int max,Op op,bool secret=false,lv_obj_t* parent=nullptr) {
        auto* o=lv_textarea_create(parent?parent:networkPanel_);
        rect(o,x,y,width,compact_?formHeight_:64);
        if(compact_)lv_obj_set_style_pad_all(o,4,0);
        lv_textarea_set_one_line(o,true);
        lv_textarea_set_max_length(o,max);
        lv_textarea_set_password_mode(o,secret);
        if(secret) lv_textarea_set_password_show_time(o,0);
        lv_obj_set_style_text_font(o,body_,0);
        bind(o,op); return o;
    }
    void selection() {
        for(unsigned i=0;i<3;++i) selected(modeButtons_[i],unsigned(mode_)==i);
        selected(authButtons_[0],security_==Security::WPA2);
        selected(authButtons_[1],security_==Security::Open);
    }
    void results() {
        for(unsigned i=0;i<scanRows_;++i) {
            const unsigned idx=page_*scanRows_+i;
            show(apRows_[i],idx<list_.count());
            if(idx>=list_.count()) continue;
            const auto& ap=list_.at(idx); CString s;
            s.Format("%s  [%s]",ap.ssid,ap.secured?"secured":"open");
            set(apText_[i],s);
        }
    }
    void action(Op op,unsigned index) {
        switch(op) {
        case OpenWeb: openWeb();break;
        case DoneKeyboard: doneKeyboard();break;
        case CloseScan: show(scanPanel_,false);show(networkPanel_,true);break;
        case CloseWeb: lv_textarea_set_text(webPassword_,"");show(webPanel_,false);show(networkPanel_,true);focus(ssid_);break;
        case WebEnable: webEnabled_=index!=0;selected(webOn_,webEnabled_);selected(webOff_,!webEnabled_);break;
        case EditWebPassword: focus(webPassword_);openKeyboard();break;
        case SaveWeb: request_=Request::SaveWeb;break;
        case Close: lv_textarea_set_text(webPassword_,"");lv_textarea_set_text(password_,""); show(root_,false); break;
        case Mode: mode_=NetMode(index); selection(); break;
        case Auth: security_=index?Security::Open:Security::WPA2; lv_textarea_set_text(password_,""); selection(); break;
        case Scan: page_=0; request_=Request::Scan;if(compact_){show(networkPanel_,false);show(scanPanel_,true);results();}break;
        case Choose: {
            unsigned idx=page_*scanRows_+index;
            if(idx<list_.count()) {
                auto& ap=list_.at(idx);
                lv_textarea_set_text(ssid_,ap.ssid);
                lv_textarea_set_text(password_,"");
                security_=ap.secured?Security::WPA2:Security::Open;
                selection(); focus(password_);
                if(compact_){show(scanPanel_,false);show(networkPanel_,true);if(ap.secured)openKeyboard();}
            }
            break;
        }
        case Prev: if(page_)--page_; results(); break;
        case Next: if((page_+1)*scanRows_<list_.count())++page_; results(); break;
        case Save: request_=Request::Save; break;
        case Forget:
            lv_textarea_set_text(ssid_,""); lv_textarea_set_text(password_,"");
            mode_=NetMode::Auto; security_=Security::WPA2; selection();
            set(status_,"Network cleared in editor. Save & restart to apply."); break;
        case EditSSID: focus(ssid_);openKeyboard();break;
        case EditPassword: focus(password_);openKeyboard();break;
        case EditCountry: focus(country_);openKeyboard();break;
        case KeyChar: if(index<keyCount_)typeKey(uint8_t(shifted_?keys_[index].upper:keys_[index].normal));break;
        case Shift: shifted_=!shifted_;updateKeys();break;
        case Space: typeKey(' ');break;
        case Erase: typeKey(127);break;
        case ClearField: if(active_)lv_textarea_set_text(active_,"");updateKeyValue();break;
        case NextField: nextField();break;
        }
    }
    int formHeight_=0;
    void buildCompact(){
        const int w=int(w_),h=int(h_),m=5,g=4;
        const int bh=limit((h-2*m-7*g)/8,28,52),stride=bh+g;
        formHeight_=bh;
        root_=panel(lv_screen_active(),0,0,w,h,0x0a1422);
        networkPanel_=panel(root_,0,0,w,h,0x0a1422);
        const int half=(w-2*m-g)/2,third=(w-2*m-2*g)/3;
        button("Back",m,m,70,bh,Close);
        label(networkPanel_,"Network",80,m+4,w-180,bh-4,false,true);
        button("Web access",w-104,m,99,bh,OpenWeb);
        status_=label(networkPanel_,"",m,m+stride,w-2*m,bh);
        const int modeY=m+2*stride;
        modeButtons_[0]=button("Auto",m,modeY,third,bh,Mode,0);
        modeButtons_[1]=button("Ethernet",m+third+g,modeY,third,bh,Mode,1);
        modeButtons_[2]=button("Wi-Fi",m+2*(third+g),modeY,third,bh,Mode,2);
        const int countryY=m+3*stride;
        label(networkPanel_,"Country",m,countryY+5,68,bh-5);
        country_=field(m+70,countryY,56,2,EditCountry);
        button("Scan networks",m+130,countryY,w-2*m-130,bh,Scan);
        const int ssidY=m+4*stride;
        label(networkPanel_,"SSID",m,ssidY+5,70,bh-5);
        ssid_=field(m+70,ssidY,w-2*m-70,32,EditSSID);
        const int passY=m+5*stride;
        label(networkPanel_,"Password",m,passY+5,70,bh-5);
        password_=field(m+70,passY,w-2*m-70,64,EditPassword,true);
        authButtons_[0]=button("WPA2",m,m+6*stride,half,bh,Auth,0);
        authButtons_[1]=button("Open network",m+half+g,m+6*stride,half,bh,Auth,1);
        button("Forget Wi-Fi",m,m+7*stride,half,bh,Forget);
        button("Save & restart",m+half+g,m+7*stride,half,bh,Save);
        scanPanel_=panel(root_,0,0,w,h,0x0a1422);
        buttonOn(scanPanel_,"Back",m,m,70,bh,CloseScan);
        label(scanPanel_,"Wi-Fi networks",80,m+4,w-90,bh,false,true);
        scanStatus_=label(scanPanel_,"Network scan",m,m+stride,w-2*m,bh);
        const int start=m+2*stride,end=h-m-bh-g;
        scanRows_=unsigned(limit((end-start)/(bh+g),2,6));
        const int rowH=(end-start)/int(scanRows_);
        for(unsigned i=0;i<scanRows_;++i)
            apRows_[i]=buttonOn(scanPanel_,"",m,start+int(i)*rowH,w-2*m,rowH-g,Choose,i,&apText_[i]);
        buttonOn(scanPanel_,"Previous",m,h-m-bh,half,bh,Prev);
        buttonOn(scanPanel_,"Next",m+half+g,h-m-bh,half,bh,Next);
        show(scanPanel_,false);
        webPanel_=panel(root_,0,0,w,h,0x0a1422);
        buttonOn(webPanel_,"Back",m,m,70,bh,CloseWeb);
        label(webPanel_,"Web access",80,m+4,w-90,bh,false,true);
        webAddress_=label(webPanel_,"Waiting for network",m,m+stride,w-2*m,bh);
        webOn_=buttonOn(webPanel_,"Enabled",m,m+2*stride,half,bh,WebEnable,1);
        webOff_=buttonOn(webPanel_,"Disabled",m+half+g,m+2*stride,half,bh,WebEnable,0);
        label(webPanel_,"Username: admin | HTTP trusted LAN only",m,m+3*stride,w-2*m,bh);
        label(webPanel_,"Password (blank keeps saved password)",m,m+4*stride,w-2*m,bh);
        webPassword_=field(m,m+5*stride,w-2*m,63,EditWebPassword,true,webPanel_);
        webStatus_=label(webPanel_,"",m,m+6*stride,w-2*m,bh);
        buttonOn(webPanel_,"Save web settings",m,m+7*stride,w-2*m,bh,SaveWeb);
        show(webPanel_,false);
        // Keyboard gets its own screen, so all keys stay on-screen at low
        // resolutions; five character rows and one row of editing actions.
        keyboard_=panel(root_,0,0,w,h,0x111f30);
        typingLabel_=label(keyboard_,"SSID",m,m,w/2-8,20,false,true);
        keyboardState_=label(keyboard_,"USB keyboard: not detected",w/2,m,w/2-m,20);
        keyValue_=label(keyboard_,"",m,27,w-2*m,24);
        const int ky=54,kg=3,step=(w-2*m+kg)/10;
        keyHeight_=(h-ky-m-5*kg)/6;
        keyRow("1234567890","!@#$%^&*()",m,ky,step,step-kg);
        keyRow("qwertyuiop","QWERTYUIOP",m,ky+(keyHeight_+kg),step,step-kg);
        keyRow("asdfghjkl;","ASDFGHJKL:",m,ky+2*(keyHeight_+kg),step,step-kg);
        keyRow("zxcvbnm,./","ZXCVBNM<>?",m,ky+3*(keyHeight_+kg),step,step-kg);
        keyRow("-=[]\\'`","_+{}|\"~",m,ky+4*(keyHeight_+kg),step,step-kg);
        const int ay=ky+5*(keyHeight_+kg),aw=(w-2*m-5*kg)/6;
        shiftButton_=buttonOn(keyboard_,"Shift",m,ay,aw,keyHeight_,Shift,0,&shiftLabel_);
        buttonOn(keyboard_,"Space",m+aw+kg,ay,aw,keyHeight_,Space);
        buttonOn(keyboard_,"Bksp",m+2*(aw+kg),ay,aw,keyHeight_,Erase);
        buttonOn(keyboard_,"Next",m+3*(aw+kg),ay,aw,keyHeight_,NextField);
        buttonOn(keyboard_,"Clear",m+4*(aw+kg),ay,aw,keyHeight_,ClearField);
        buttonOn(keyboard_,"Done",m+5*(aw+kg),ay,aw,keyHeight_,DoneKeyboard);
        show(keyboard_,false);focus(ssid_);show(root_,false);
    }
public:
    NetworkUI(Settings& s,const ScanList& list,unsigned width,unsigned height,WebSettings* web=nullptr)
        :current_(s),list_(list),web_(web?*web:fallbackWeb_),w_(width),h_(height),compact_(compactLayout(width,height)),mode_(s.mode) {
        const bool full=w_>=1600&&h_>=900, mid=w_>=1152&&h_>=640;
        body_=full?&lv_font_montserrat_24:mid?&lv_font_montserrat_18:&lv_font_montserrat_12;
        heading_=full?&lv_font_montserrat_40:mid?&lv_font_montserrat_28:&lv_font_montserrat_16;
        if(compact_){
            body_=h_>=600?&lv_font_montserrat_16:&lv_font_montserrat_12;
            heading_=h_>=600?&lv_font_montserrat_18:&lv_font_montserrat_16;
            buildCompact();return;
        }
        root_=panel(lv_screen_active(),0,0,1920,1080,0x0a1422);
        networkPanel_=panel(root_,0,0,1920,650,0x0a1422);
        button("Back",24,22,150,68,Close);
        label(networkPanel_,"Network settings",195,24,1100,60,false,true);
        button("Web access",1480,22,416,68,OpenWeb);
        status_=label(networkPanel_,"",24,96,1872,46);
        modeButtons_[0]=button("Auto (wired first)",24,155,370,64,Mode,0);
        modeButtons_[1]=button("Ethernet",410,155,240,64,Mode,1);
        modeButtons_[2]=button("Wi-Fi",666,155,230,64,Mode,2);
        label(networkPanel_,"Country (ISO 2 letters)",940,174,360,44);
        country_=field(1320,155,180,2,EditCountry);
        button("Scan networks",1520,155,376,64,Scan);
        scanStatus_=label(networkPanel_,"Network scan",24,239,950,40);
        for(unsigned i=0;i<6;++i)
            apRows_[i]=button("",24,294+i*48,856,44,Choose,i,&apText_[i]);
        button("Previous",24,590,250,56,Prev);
        button("Next",294,590,250,56,Next);
        label(networkPanel_,"SSID",920,244,900,36);
        ssid_=field(920,286,976,32,EditSSID);
        label(networkPanel_,"Wi-Fi password (blank keeps saved key for same SSID)",920,362,976,40);
        password_=field(920,403,976,64,EditPassword,true);
        authButtons_[0]=button("WPA2 Personal",920,481,470,60,Auth,0);
        authButtons_[1]=button("Open network",1410,481,486,60,Auth,1);
        button("Forget Wi-Fi",920,582,380,64,Forget);
        button("Save & restart",1320,582,576,64,Save);
        webPanel_=panel(root_,0,0,1920,650,0x0a1422);
        buttonOn(webPanel_,"Back",24,22,150,68,CloseWeb);
        label(webPanel_,"Web access",195,24,1100,60,false,true);
        webAddress_=label(webPanel_,"Address: waiting for network",24,105,1872,46);
        webOn_=buttonOn(webPanel_,"Enabled",24,160,400,64,WebEnable,1);
        webOff_=buttonOn(webPanel_,"Disabled",440,160,400,64,WebEnable,0);
        label(webPanel_,"Read-only dashboard and SD recordings. Username: admin",24,250,1872,42);
        label(webPanel_,"New password (8-63 characters; blank keeps saved password)",24,305,1872,44);
        webPassword_=field(24,355,1872,63,EditWebPassword,true,webPanel_);
        label(webPanel_,"HTTP only: trusted LAN, no Internet exposure. Use a unique password.",24,445,1872,44);
        webStatus_=label(webPanel_,"",24,504,1872,42);
        buttonOn(webPanel_,"Save web settings",1300,580,596,64,SaveWeb);
        show(webPanel_,false);
        typingLabel_=label(root_,"Typing into: SSID",24,652,1260,39);
        keyboardState_=label(root_,"USB keyboard: not detected",1290,652,606,39);
        buildKeyboard();
        focus(ssid_);
        show(root_,false);
    }
    void open() {
        if(compact_){show(scanPanel_,false);show(keyboard_,false);keyboardOpen_=false;}
        show(webPanel_,false);show(networkPanel_,true);lv_textarea_set_text(webPassword_,"");
        mode_=current_.mode;
        security_=current_.security==Security::Open?Security::Open:Security::WPA2;
        lv_textarea_set_text(ssid_,current_.ssid); lv_textarea_set_text(password_,"");
        lv_textarea_set_text(country_,current_.country);
        shifted_=false;updateKeys();focus(ssid_);
        page_=0; selection(); results();
        set(status_,"Changes apply on restart. Wi-Fi credentials stay on this SD card.");
        show(root_,true);
    }
    static void openCallback(void* ctx) { static_cast<NetworkUI*>(ctx)->open(); }
    bool opened() const { return !lv_obj_has_flag(root_,LV_OBJ_FLAG_HIDDEN); }
    // Called only from the main UI loop, or from a mouse/touch click.
    // Appending/deleting at the end works independently of LVGL input focus.
    void typeKey(uint8_t code) {
        if(!opened()||!active_)return;
        if(code==9||code==10||code==13){nextField();return;}
        const char* text=lv_textarea_get_text(active_);
        const size_t limit=active_==country_?2u:active_==ssid_?32u:active_==webPassword_?63u:64u;
        size_t count=strlen(text);
        if(count>limit)return;
        char buffer[65]{};
        if(code==8||code==127) {
            if(!count)return;
            memcpy(buffer,text,--count);
        }else{
            if(code<32||code>126||count==limit)return;
            if(active_==country_) {
                if(code>='a'&&code<='z')code-=32;
                if(code<'A'||code>'Z')return;
            }
            memcpy(buffer,text,count);buffer[count++]=char(code);
        }
        buffer[count]=0;
        lv_textarea_set_text(active_,buffer);updateKeyValue();
        volatile char* wipe=buffer;for(unsigned i=0;i<sizeof(buffer);++i)wipe[i]=0;
    }
    void setKeyboardPresent(bool present){set(keyboardState_,present?"USB keyboard: connected":"USB keyboard: not detected");}
    Request take(){ auto r=request_; request_=Request::None; return r; }
    const char* scanCountry() const { return lv_textarea_get_text(country_); }
    void message(const char* s){set(status_,s);}
    void scanMessage(const char* s){set(scanStatus_,s);results();}
    bool candidate(Settings& s,char (&password)[65]) {
        s=current_; s.mode=mode_;
        const char* ssid=lv_textarea_get_text(ssid_),*country=lv_textarea_get_text(country_);
        const char* pass=lv_textarea_get_text(password_);
        if(!validCountry(country)) { message("Enter the correct two-letter country code, e.g. GB."); return false; }
        memcpy(s.country,country,3);
        if(!ssid[0]) {
            s.ssid[0]=0; s.security=Security::None; memset(s.psk,0,32);
            password[0]=0; return true;
        }
        if(!validSsid(ssid)) { message("SSID must be 1-32 printable ASCII bytes (no quotes or backslash)."); return false; }
        const bool reuse=current_.security==Security::WPA2&&!strcmp(current_.ssid,ssid)&&!pass[0];
        memcpy(s.ssid,ssid,strlen(ssid)+1); s.security=security_;
        if(security_==Security::Open) {
            password[0]=0; memset(s.psk,0,32); return true;
        }
        if(reuse) { password[0]=0; return true; }
        if(!printable(pass,8,64) || (strlen(pass)==64&&!hexPsk(pass,s.psk))) {
            message("WPA2 needs 8-63 printable characters or 64 hexadecimal digits."); return false;
        }
        memcpy(password,pass,strlen(pass)+1);
        return true;
    }
    void openWeb(){
        lv_textarea_set_text(password_,"");lv_textarea_set_text(webPassword_,"");
        webEnabled_=web_.enabled;selected(webOn_,webEnabled_);selected(webOff_,!webEnabled_);
        webMessage(web_.configured?"Saved password exists. Blank keeps it.":"Set a password before enabling.");
        show(networkPanel_,false);show(webPanel_,true);focus(webPassword_);
    }
    void webMessage(const char* msg){set(webStatus_,msg);}
    void webAddress(const char* ip){CString s;s.Format("Web address: http://%s/   |   %s",ip,web_.enabled?"Enabled":"Disabled");set(webAddress_,s);}
    bool webCandidate(WebSettings& value,char (&pass)[64]){
        value=web_;value.enabled=webEnabled_;
        const char* p=lv_textarea_get_text(webPassword_);
        if(*p&&!printable(p,8,63)){webMessage("Password must be 8-63 printable characters.");return false;}
        if(value.enabled&&!value.configured&&!*p){webMessage("Set a password before enabling.");return false;}
        memcpy(pass,p,strlen(p)+1);return true;
    }
    void clearWebPassword(){lv_textarea_set_text(webPassword_,"");}
    void clearPassword(){lv_textarea_set_text(password_,"");}
};
}
