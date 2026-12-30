#include <cassert>
#include <cstdio>
#include "../circle-app/network_ui.h"
using namespace pcstats_pi;
static bool visible(lv_obj_t* o){ for(;o;o=o->parent)if(o->flags&LV_OBJ_FLAG_HIDDEN)return false;return true;}
static void click(const char* text) {
    for(auto& o:objects) if(o->text==text&&visible(o.get())) {
        auto* p=o.get(); for(;p&&!p->cb;p=p->parent){}
        if(p&&p->cb) { lv_event_t e{p->data};p->cb(&e);return;}
    }
    std::fprintf(stderr,"No button %s\n",text);assert(false);
}
int main(){
    Settings saved,candidate;
    strcpy(saved.ssid,"Test lab"); saved.security=Security::WPA2;
    saved.psk[0]=42;
    ScanList list;
    NetworkUI ui(saved,list,1920,1080);
    assert(!ui.opened());ui.open();assert(ui.opened());
    bool ascii[127]{};
    auto capture=[&](){
        for(auto& o:objects)if(visible(o.get())&&o->text.size()==1){
            unsigned char c=o->text[0];if(c<=126)ascii[c]=true;
        }
    };
    capture();click("Shift");capture();click("Lowercase");
    for(unsigned i=33;i<=126;++i)assert(ascii[i]);
    unsigned passwordFields=0;
    for(auto& o:objects)if(o->passwordMode){assert(o->maxLength==64||o->maxLength==63);++passwordFields;}
    assert(passwordFields==2);
    click("Wi-Fi");click("Save & restart");
    assert(ui.take()==NetworkUI::Request::Save);
    char pass[65]{};
    assert(ui.candidate(candidate,pass)&&candidate.mode==NetMode::Wifi&&candidate.psk[0]==42&&!pass[0]);
    click("Scan networks");assert(ui.take()==NetworkUI::Request::Scan);
    click("Forget Wi-Fi");click("Save & restart");
    assert(ui.take()==NetworkUI::Request::Save);
    assert(ui.candidate(candidate,pass)&&!hasWifi(candidate)&&candidate.mode==NetMode::Auto);
    // After clearing Wi-Fi, SSID is still active; test mouse-only entry.
    click("Clear field");click("Shift");click("L");click("Lowercase");
    click("a");click("b");click("Space");click("1");
    click("Backspace");click("2");
    click("Next field"); // SSID -> password
    click("Shift");click("P");click("Lowercase");
    click("a");click("s");click("s");click("Shift");click("!");click("Lowercase");
    ui.typeKey('2');ui.typeKey('3');ui.typeKey('4');
    assert(ui.candidate(candidate,pass)&&!strcmp(candidate.ssid,"Lab 2")&&!strcmp(pass,"Pass!234"));
    click("Clear field");for(unsigned i=0;i<70;++i)ui.typeKey('a');
    assert(ui.candidate(candidate,pass)&&strlen(pass)==64);
    // The physical keyboard can navigate using Tab and edit country.
    ui.typeKey(9);click("Clear field");ui.typeKey('g');ui.typeKey('b');ui.typeKey('x');
    assert(ui.candidate(candidate,pass)&&!strcmp(candidate.country,"GB"));
    ui.setKeyboardPresent(true);
    bool keyboardFound=false;for(auto& o:objects)if(o->text=="USB keyboard: connected"&&visible(o.get()))keyboardFound=true;
    assert(keyboardFound);
    click("Back");assert(!ui.opened());ui.typeKey('x');ui.open();
    assert(ui.candidate(candidate,pass)&&!strcmp(candidate.ssid,"Test lab")&&!pass[0]);
    click("Web access");click("Enabled");click("Save web settings");
    assert(ui.take()==NetworkUI::Request::SaveWeb);
    WebSettings wc;char wp[64]{};
    assert(!ui.webCandidate(wc,wp));
    for(char c:std::string("Password!123"))ui.typeKey(c);
    assert(ui.webCandidate(wc,wp)&&wc.enabled&&!strcmp(wp,"Password!123"));
    ui.clearWebPassword();assert(!ui.webCandidate(wc,wp));
    click("Back");assert(ui.opened());click("Back");assert(!ui.opened());
    for(auto& o:objects) if(o->parent&&o->parent!=lv_screen_active())
        assert(o->x>=0&&o->y>=0&&o->x+o->w<=o->parent->w&&o->y+o->h<=o->parent->h);
    std::puts("Network UI test double: visible ASCII keys, password settings, field bounds, scan, forget and layout passed");
}
