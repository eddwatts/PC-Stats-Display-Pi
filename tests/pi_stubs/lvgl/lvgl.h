#pragma once
// Narrow host-side UI test double: NOT the native LVGL library. Mirrors
// signatures used by the dashboard; verifies callbacks and model-to-UI state.
#include <stdint.h>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
struct lv_font_t { int size; };
inline const lv_font_t lv_font_montserrat_12{12},lv_font_montserrat_14{14},
    lv_font_montserrat_16{16},lv_font_montserrat_18{18},lv_font_montserrat_24{24},
    lv_font_montserrat_28{28},lv_font_montserrat_32{32},lv_font_montserrat_40{40},
    lv_font_montserrat_48{48};
typedef uint32_t lv_color_t;
enum { LV_OPA_COVER=255,LV_OBJ_FLAG_HIDDEN=1,LV_OBJ_FLAG_SCROLLABLE=2,LV_OBJ_FLAG_CLICKABLE=4,
    LV_STATE_CHECKED=1,LV_STATE_PRESSED=2,LV_TEXT_ALIGN_LEFT=0,LV_TEXT_ALIGN_CENTER=1,
    LV_LABEL_LONG_DOT=0,LV_EVENT_CLICKED=1, LV_PART_MAIN=0,LV_PART_INDICATOR=1,
    LV_PART_KNOB=2,LV_PART_ITEMS=3,LV_CHART_TYPE_LINE=1,LV_CHART_AXIS_PRIMARY_Y=0,LV_ALIGN_TOP_LEFT=0 };
constexpr int32_t LV_CHART_POINT_NONE=INT32_MAX;
struct lv_event_t { void* data; };
struct lv_chart_series_t { std::vector<int32_t> y; uint32_t color=0; };
struct lv_obj_t {
    lv_obj_t* parent=nullptr;
    std::string text;
    std::vector<lv_obj_t*> children;
    int x=0,y=0,w=0,h=0,flags=0,state=0,value=0;
    uint32_t pointCount=0,arcColor=0,maxLength=0;
    bool passwordMode=false;
    lv_chart_series_t series;
    void (*cb)(lv_event_t*)=nullptr;
    void* data=nullptr;
};
inline std::vector<std::unique_ptr<lv_obj_t>> objects;
inline lv_obj_t* create_object(lv_obj_t* parent) {
    objects.emplace_back(new lv_obj_t);
    auto* o=objects.back().get(); o->parent=parent;
    if(parent) parent->children.push_back(o);
    return o;
}
inline lv_obj_t* lv_screen_active() { static auto* screen=create_object(nullptr); return screen; }
inline lv_obj_t* lv_obj_create(lv_obj_t* p) { return create_object(p); }
inline lv_obj_t* lv_label_create(lv_obj_t* p) { return create_object(p); }
inline lv_obj_t* lv_arc_create(lv_obj_t* p) { return create_object(p); }
inline lv_obj_t* lv_chart_create(lv_obj_t* p) { return create_object(p); }
inline lv_color_t lv_color_hex(uint32_t v) { return v; }
inline void lv_obj_set_align(lv_obj_t*,int) {}
inline void lv_obj_set_pos(lv_obj_t* o,int x,int y) { o->x=x; o->y=y; }
inline void lv_obj_set_size(lv_obj_t* o,int w,int h) { o->w=w; o->h=h; }
inline void lv_obj_add_flag(lv_obj_t* o,int f) { o->flags|=f; }
inline void lv_obj_remove_flag(lv_obj_t* o,int f) { o->flags&=~f; }
inline bool lv_obj_has_flag(lv_obj_t* o,int f) { return (o->flags&f)==f; }
inline void lv_obj_add_state(lv_obj_t* o,int f) { o->state|=f; }
inline void lv_obj_remove_state(lv_obj_t* o,int f) { o->state&=~f; }
inline bool lv_obj_has_state(lv_obj_t* o,int f) { return (o->state&f)==f; }
inline void lv_label_set_text(lv_obj_t* o,const char* t) { o->text=t; }
inline const char* lv_label_get_text(lv_obj_t* o) { return o->text.c_str(); }
inline void lv_label_set_long_mode(lv_obj_t*,int) {}
inline void lv_obj_add_event_cb(lv_obj_t* o,void (*cb)(lv_event_t*),int,void* data) { o->cb=cb; o->data=data; }
inline void* lv_event_get_user_data(lv_event_t* e) { return e->data; }
inline void lv_obj_remove_style_all(lv_obj_t*) {}
inline void lv_obj_remove_style(lv_obj_t*,void*,int) {}
#define STYLE(name) inline void lv_obj_set_style_##name(lv_obj_t*,int,int) {}
STYLE(bg_color) STYLE(bg_opa) STYLE(border_color) STYLE(border_width) STYLE(radius) STYLE(pad_all)
STYLE(text_color) STYLE(text_align) STYLE(arc_width) STYLE(line_color)
STYLE(line_width) STYLE(width) STYLE(height)
#undef STYLE
inline void lv_obj_set_style_arc_color(lv_obj_t* o,int c,int part){if(part==LV_PART_INDICATOR)o->arcColor=uint32_t(c);}
inline void lv_obj_set_style_text_font(lv_obj_t*,const lv_font_t*,int) {}
inline void lv_arc_set_bg_angles(lv_obj_t*,int,int) {}
inline void lv_arc_set_rotation(lv_obj_t*,int) {}
inline void lv_arc_set_range(lv_obj_t*,int,int) {}
inline void lv_arc_set_value(lv_obj_t* o,int value) { o->value=value; }
inline void lv_chart_set_type(lv_obj_t*,int) {}
inline void lv_chart_set_point_count(lv_obj_t* o,uint32_t n) { o->pointCount=n; }
inline void lv_chart_set_div_line_count(lv_obj_t*,int,int) {}
inline lv_chart_series_t* lv_chart_add_series(lv_obj_t* o,lv_color_t c,int) { o->series.color=c;o->series.y.resize(o->pointCount); return &o->series; }
inline void lv_chart_set_series_color(lv_obj_t*,lv_chart_series_t* s,lv_color_t c) {s->color=c;}
inline void lv_chart_set_axis_range(lv_obj_t*,int,int32_t,int32_t) {}
inline int32_t* lv_chart_get_series_y_array(lv_obj_t*,lv_chart_series_t* s) { return s->y.data(); }
inline void lv_chart_refresh(lv_obj_t*) {}
inline lv_obj_t* lv_textarea_create(lv_obj_t* p){return create_object(p);}
inline lv_obj_t* lv_keyboard_create(lv_obj_t* p){return create_object(p);}
inline void lv_textarea_set_one_line(lv_obj_t*,bool){}
inline void lv_textarea_set_max_length(lv_obj_t* o,uint32_t n){o->maxLength=n;}
inline void lv_textarea_set_password_mode(lv_obj_t* o,bool enabled){o->passwordMode=enabled;}
inline void lv_textarea_set_password_show_time(lv_obj_t*,uint32_t){}
inline void lv_textarea_set_text(lv_obj_t* o,const char* t){o->text=t;}
inline const char* lv_textarea_get_text(lv_obj_t* o){return o->text.c_str();}
inline void lv_keyboard_set_textarea(lv_obj_t*,lv_obj_t*){}

enum {LV_INDEV_TYPE_POINTER=1,LV_INDEV_STATE_RELEASED=0,LV_INDEV_STATE_PRESSED=1};
struct lv_point_t {int32_t x=0,y=0;};
struct lv_indev_data_t {lv_point_t point;int state=0;bool continue_reading=false;};
struct lv_indev_t {void(*read)(lv_indev_t*,lv_indev_data_t*)=nullptr;unsigned resets=0;};
inline lv_indev_t testIndev;
inline lv_indev_t* lv_indev_create(){return &testIndev;}
inline void lv_indev_set_type(lv_indev_t*,int){}
inline void lv_indev_set_read_cb(lv_indev_t* p,void(*cb)(lv_indev_t*,lv_indev_data_t*)){p->read=cb;}
inline void lv_indev_reset(lv_indev_t* p,lv_obj_t*){++p->resets;}
inline void lv_obj_move_foreground(lv_obj_t*){}
