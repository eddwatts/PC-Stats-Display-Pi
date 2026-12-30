#include <cassert>
#include <cstdio>
#include <string>
// Circle memorymap.h defines this before the dashboard is included.
#define PAGE_SIZE 4096
#include "../circle-app/dashboard.h"

static_assert(PAGE_SIZE == 4096, "Circle macro must remain intact");
using namespace pcstats_pi;
static bool is_visible(lv_obj_t* o) {
    for(;o;o=o->parent) if(lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)) return false;
    return true;
}
static lv_obj_t* find(const char* text,bool visible=true) {
    for(auto& o:objects) if(o->text==text&&(!visible||is_visible(o.get()))) return o.get();
    return nullptr;
}
static void click(const char* label) {
    auto* o=find(label);
    if (!o) std::fprintf(stderr,"No label: %s\n",label);
    assert(o);
    for(;o&&!o->cb;o=o->parent) {}
    assert(o&&o->cb&&is_visible(o)); lv_event_t e{o->data}; o->cb(&e);
}
static void feed(Model& m,unsigned id,const char* name,unsigned t,uint32_t now) {
    char packet[512];
    int len=snprintf(packet,sizeof(packet),
        "{\"v\":1,\"id\":\"%032x\",\"session\":\"0123456789abcdef\",\"seq\":%u,\"utc_ms\":null,"
        "\"name\":\"%s\",\"cpu\":\"Example CPU\",\"gpu\":\"Example GPU\",\"cv\":%u,\"gv\":3,"
        "\"values\":[%u,550,null,900,500,null,null,412],\"faults\":1,"
        "\"down_kib_s\":0,\"up_kib_s\":null}",id,now,name,id==1?1u:2u,t);
    assert(m.receive(packet,len,now,id));
}
int main() {
    static pcstats::HistoryEntry records[32*pcstats_net::MAX_HOSTS]{};
    Model model(records,32);
    Dashboard ui(model,1920,1080);
    ui.update(0,"Ethernet","192.168.1.1",0,32);
    assert(find("Waiting for PC Stats"));
    feed(model,1,"PC-A",520,1000);
    feed(model,2,"PC-B",700,1000);
    ui.update(1000,"Ethernet","192.168.1.1",0,32);
    assert(find("52.0 C")&&find("FAULT")&&find("55.0%"));
    auto gauge=[&](const char* name){
        auto* label=find(name);assert(label);
        for(auto* child:label->parent->children)if(child->arcColor)return child->arcColor;
        return uint32_t(0);
    };
    assert(gauge("CPU temperature")==0x409CFF&&gauge("GPU load")==0x76CF45);
    click("C  /  F");
    ui.update(1001,"Ethernet","192.168.1.1",0,32);
    assert(find("125.6 F"));
    click("PC-B");
    ui.update(1002,"Ethernet","192.168.1.1",0,32);
    assert(model.selected()==1&&find("158.0 F"));
    assert(gauge("CPU temperature")==0xF06464);
    click("CPU temperature");
    ui.update(1003,"Ethernet","192.168.1.1",0,32);
    assert(find("PC-B  |  CPU temperature")&&find("10 min ago"));
    bool redGraph=false;for(auto& o:objects)if(o->pointCount&&o->series.color==0xF06464)redGraph=true;assert(redGraph);
    click("12 hours");
    ui.update(1004,"Ethernet","192.168.1.1",0,32);
    assert(find("12 hours ago")&&find("1 valid samples   |   Peak 158.0 F"));
    click("Back");
    ui.update(1005,"Ethernet","192.168.1.1",0,32);
    click("PC-A");
    ui.update(1006,"Ethernet","192.168.1.1",0,32);
    assert(model.selected()==0&&find("125.6 F"));
    for(unsigned id=3;id<=16;++id) {
        char name[12]; snprintf(name,sizeof(name),"PC-%u",id); feed(model,id,name,500,2000);
    }
    ui.update(2006,"Ethernet","192.168.1.1",0,32);
    click("Next"); ui.update(2007,"Ethernet","192.168.1.1",0,32);
    click("PC-16"); ui.update(2008,"Ethernet","192.168.1.1",0,32);
    assert(model.selected()==15);
    ui.update(8000,"Ethernet","192.168.1.1",0,32);
    assert(find("No live data - history")&&!find("FAULT"));
    // Validate all controls' parent-relative layout on the target framebuffer.
    for(auto& o:objects) if(o->parent&&o->parent!=lv_screen_active()) {
        assert(o->x>=0&&o->y>=0&&o->x+o->w<=o->parent->w&&o->y+o->h<=o->parent->h);
    }
    std::puts("Pi dashboard test double: selection, range buttons, C/F, stale and layout passed");
}
