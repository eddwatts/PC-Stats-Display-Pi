#include <cassert>
#include <cstdio>
#include "../circle-app/recording_ui.h"
using namespace pcstats_pi;
static bool visible(lv_obj_t* o){for(;o;o=o->parent)if(lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN))return false;return true;}
static void click(const char* s){
    for(auto& o:objects)if(o->text==s&&visible(o.get())){
        auto* target=o.get();while(target&&!target->cb)target=target->parent;
        assert(target&&target->cb);lv_event_t e{target->data};target->cb(&e);return;
    }assert(false);
}
int main(){
    Model model(nullptr,0);
    const char* packet="{\"v\":1,\"id\":\"11111111111111111111111111111111\",\"session\":\"0123456789abcdef\",\"seq\":1,\"utc_ms\":null,\"name\":\"Lab\",\"cpu\":\"CPU\",\"gpu\":\"GPU\",\"cv\":1,\"gv\":3,\"values\":[520,40,null,null,400,null,null,null],\"faults\":0,\"down_kib_s\":null,\"up_kib_s\":null}";
    assert(model.receive(packet,strlen(packet),100,1));
    RecordingSettings settings;RecordingUI ui(settings,model,true,1920,1080);
    ui.open();click("Selected PCs");click("Lab  |  111111");click("7 days");
    click("Save recording settings");assert(ui.take()==RecordingUI::Request::Save);
    auto draft=ui.candidate();assert(draft.days==7&&draft.mode==RecordMode::Selected&&draft.contains(model.hosts().at(0).frame.id));
    assert(settings.days==30);settings=draft;click("Flush now");assert(ui.take()==RecordingUI::Request::Flush);
    click("Back");assert(!ui.opened());ui.open();assert(ui.candidate().days==7);
    for(auto& o:objects)if(o->parent&&o->parent!=lv_screen_active())
        assert(o->x>=0&&o->y>=0&&o->x+o->w<=o->parent->w&&o->y+o->h<=o->parent->h);
    std::puts("Pi recording menu: modes, retention, selected host and layout passed");
}
