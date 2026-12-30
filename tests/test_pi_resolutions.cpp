#include <cassert>
#include <cstdio>
#include <string>
#include "../circle-app/dashboard.h"
#include "../circle-app/network_ui.h"
#include "../circle-app/recording_ui.h"
using namespace pcstats_pi;
static bool shown(lv_obj_t* o){for(;o;o=o->parent)if(lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN))return false;return true;}
static lv_obj_t* find(size_t start,const char* text){
    for(size_t i=objects.size();i>start;--i){auto* o=objects[i-1].get();if(shown(o)&&o->text==text)return o;}
    return nullptr;
}
static void click(lv_obj_t* o){assert(o);for(;o&&!o->cb;o=o->parent){}assert(o&&shown(o));lv_event_t e{o->data};o->cb(&e);}
static void click(size_t start,const char* text){auto* o=find(start,text);if(!o)fprintf(stderr,"Missing %s\n",text);click(o);}
static void bounds(size_t start,unsigned w,unsigned h){
    for(size_t i=start;i<objects.size();++i){
        auto* o=objects[i].get();if(!o->parent)continue;
        int pw=o->parent==lv_screen_active()?int(w):o->parent->w;
        int ph=o->parent==lv_screen_active()?int(h):o->parent->h;
        if(o->x<0||o->y<0||o->w<=0||o->h<=0||o->x+o->w>pw||o->y+o->h>ph){
            fprintf(stderr,"%ux%u: '%s' child=%d,%d,%d,%d parent=%d,%d\n",w,h,o->text.c_str(),o->x,o->y,o->w,o->h,pw,ph);
            assert(false);
        }
    }
}
int main(){
    const unsigned sizes[][2]={{480,272},{480,320},{800,480},{1024,600},{1024,768},{1280,720},{1280,800},{320,480},{600,1024},{1920,1080},{1600,900},{2560,1440}};
    for(auto& size:sizes){
        const unsigned w=size[0],h=size[1];const bool compact=compactLayout(w,h);
        Model model(nullptr,0);size_t start=objects.size();Dashboard ui(model,w,h);
        ui.update(0,"Ethernet","192.168.1.217",0,0);
        assert(find(start,"Waiting for PC Stats"));
        click(start,compact?"CPU temp":"CPU temperature");ui.update(1,"Ethernet","192.168.1.217",0,0);
        click(start,"12 hours");ui.update(2,"Ethernet","192.168.1.217",0,0);assert(find(start,"12 hours ago"));
        click(start,"Back");ui.update(3,"Ethernet","192.168.1.217",0,0);
        if(compact){click(start,"PCs");ui.update(4,"Ethernet","192.168.1.217",0,0);assert(find(start,"Computers"));click(start,"Back");}
        bounds(start,w,h);
        start=objects.size();
        Settings settings;ScanList scan;WebSettings web;NetworkUI net(settings,scan,w,h,&web);net.open();
        if(compact){
            lv_obj_t* ssid=nullptr;
            for(size_t i=start;i<objects.size();++i)if(objects[i]->maxLength==32)ssid=objects[i].get();
            click(ssid);bool seen[127]{};
            auto capture=[&](){for(size_t i=start;i<objects.size();++i)if(shown(objects[i].get())&&objects[i]->text.size()==1){
                unsigned char c=objects[i]->text[0];if(c<127)seen[c]=true;}};
            capture();click(start,"Shift");capture();click(start,"abc");
            for(unsigned c=33;c<127;++c)assert(seen[c]);
            for(char c:std::string("Lab"))net.typeKey(c);
            click(start,"Next");for(char c:std::string("Password123"))net.typeKey(c);
            click(start,"Done");
            Settings cand;char pass[65]{};assert(net.candidate(cand,pass)&&!strcmp(cand.ssid,"Lab")&&!strcmp(pass,"Password123"));
            click(start,"Scan networks");assert(net.take()==NetworkUI::Request::Scan);click(start,"Back");
            click(start,"Web access");click(start,"Enabled");
            lv_obj_t* field=nullptr;for(size_t i=start;i<objects.size();++i)if(objects[i]->maxLength==63)field=objects[i].get();
            click(field);for(char c:std::string("Webpassword"))net.typeKey(c);click(start,"Done");
            click(start,"Save web settings");assert(net.take()==NetworkUI::Request::SaveWeb);
            WebSettings ws;char pw[64];assert(net.webCandidate(ws,pw)&&ws.enabled&&!strcmp(pw,"Webpassword"));
            click(start,"Back");assert(net.opened());
        }
        bounds(start,w,h);
        start=objects.size();
        RecordingSettings rs;RecordingUI rec(rs,model,true,w,h);rec.open();
        click(start,"All PCs");click(start,compact?"30d":"30 days");
        click(start,compact?"Save":"Save recording settings");assert(rec.take()==RecordingUI::Request::Save);
        assert(rec.candidate().mode==RecordMode::All&&rec.candidate().days==30);
        rec.update(1,2,0,0,0,true);
        bounds(start,w,h);
        fprintf(stdout,"%ux%u %s: dashboard, graphs, keyboard, network/web and recording controls in bounds\n",w,h,compact?"compact":"wide");
    }
}
