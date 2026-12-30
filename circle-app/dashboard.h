#pragma once
#include <lvgl/lvgl.h>
#include <circle/string.h>
#include <stdint.h>
#include <string.h>
#include "core/pi_model.h"
#include "core/pi_graph.h"
#include "core/pi_colors.h"

namespace pcstats_pi {
class Dashboard {
    static constexpr unsigned kHostsPerPage=8;
    Model& model_;
    void (*openSettings_)(void*)=nullptr;
    void* settingsContext_=nullptr;
    void (*openRecording_)(void*)=nullptr;
    void* recordingContext_=nullptr;
    unsigned w_,h_;
    lv_obj_t* root_=nullptr;
    lv_obj_t* name_=nullptr;
    lv_obj_t* connection_=nullptr;
    lv_obj_t* cpu_=nullptr;
    lv_obj_t* gpu_=nullptr;
    lv_obj_t* network_=nullptr;
    lv_obj_t* diagnostics_=nullptr;
    lv_obj_t* capacity_=nullptr;
    lv_obj_t* recordStatus_=nullptr;
    lv_obj_t* pageLabel_=nullptr;
    lv_obj_t* unitLabel_=nullptr;
    lv_obj_t* graph_=nullptr;
    lv_obj_t* graphTitle_=nullptr;
    lv_obj_t* graphValue_=nullptr;
    lv_obj_t* graphStats_=nullptr;
    lv_obj_t* graphMax_=nullptr;
    lv_obj_t* graphMid_=nullptr;
    lv_obj_t* graphMin_=nullptr;
    lv_obj_t* graphTime_=nullptr;
    lv_obj_t* chart_=nullptr;
    lv_chart_series_t* series_=nullptr;
    lv_obj_t* ranges_[6]{};
    lv_obj_t* hostButtons_[kHostsPerPage]{};
    lv_obj_t* hostNames_[kHostsPerPage]{};
    lv_obj_t* hostStatus_[kHostsPerPage]{};
    lv_obj_t* card_[8]{};
    lv_obj_t* arc_[8]{};
    lv_obj_t* values_[8]{};
    lv_obj_t* hints_[8]{};
    unsigned page_=0,channel_=0,range_=0;
    bool graphOpen_=false,dirty_=true;
    uint32_t last_=0;
    pcstats_units::TemperatureUnit unit_=pcstats_units::TemperatureUnit::Celsius;
    struct Action { Dashboard* self; unsigned action; unsigned index; };
    Action actions_[32]{};
    unsigned actionCount_=0;
    enum { SELECT,OPEN_GRAPH,BACK,RANGE,PREV,NEXT,UNIT,SETTINGS,RECORDING };
    const lv_font_t* small_;
    const lv_font_t* heading_;
    const lv_font_t* valueFont_;
    const lv_font_t* titleFont_;
    int32_t x(int32_t v) const { return int32_t(int64_t(v)*w_/1920); }
    int32_t y(int32_t v) const { return int32_t(int64_t(v)*h_/1080); }
    static lv_color_t color(uint32_t value) { return lv_color_hex(value); }
    static void set(lv_obj_t* label,const char* value) {
        if (strcmp(lv_label_get_text(label),value)) lv_label_set_text(label,value);
    }
    static void visible(lv_obj_t* o,bool show) {
        if (show && lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)) lv_obj_remove_flag(o,LV_OBJ_FLAG_HIDDEN);
        if (!show && !lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)) lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);
    }
    static void selected(lv_obj_t* o,bool on) {
        if (on) { if (!lv_obj_has_state(o,LV_STATE_CHECKED)) lv_obj_add_state(o,LV_STATE_CHECKED); }
        else if (lv_obj_has_state(o,LV_STATE_CHECKED)) lv_obj_remove_state(o,LV_STATE_CHECKED);
    }
    void rect(lv_obj_t* o,int px,int py,int width,int height) {
        lv_obj_set_pos(o,x(px),y(py)); lv_obj_set_size(o,x(width),y(height));
    }
    lv_obj_t* panel(lv_obj_t* parent,int px,int py,int width,int height,uint32_t bg,uint32_t border=0x26374A,int radius=18) {
        auto* o=lv_obj_create(parent);
        lv_obj_remove_style_all(o);
        rect(o,px,py,width,height);
        lv_obj_set_style_bg_color(o,color(bg),0);
        lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
        lv_obj_set_style_border_color(o,color(border),0);
        lv_obj_set_style_border_width(o,1,0);
        lv_obj_set_style_radius(o,x(radius),0);
        lv_obj_set_style_pad_all(o,0,0);
        lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);
        return o;
    }
    lv_obj_t* label(lv_obj_t* parent,const char* value,int px,int py,int width,int height,
                    const lv_font_t* font,uint32_t fg=0xE2E8F0,bool centered=false) {
        auto* o=lv_label_create(parent);
        lv_obj_set_style_text_font(o,font,0);
        lv_obj_set_style_text_color(o,color(fg),0);
        lv_obj_set_style_text_align(o,centered?LV_TEXT_ALIGN_CENTER:LV_TEXT_ALIGN_LEFT,0);
        lv_label_set_long_mode(o,LV_LABEL_LONG_DOT);
        rect(o,px,py,width,height);
        lv_label_set_text(o,value);
        return o;
    }
    static void clicked(lv_event_t* event) {
        auto* a=static_cast<Action*>(lv_event_get_user_data(event));
        if (a) a->self->action(a->action,a->index);
    }
    void bind(lv_obj_t* o,unsigned kind,unsigned idx=0) {
        if (actionCount_>=sizeof(actions_)/sizeof(actions_[0])) return;
        auto& a=actions_[actionCount_++]; a={this,kind,idx};
        lv_obj_add_flag(o,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(o,clicked,LV_EVENT_CLICKED,&a);
    }
    lv_obj_t* button(lv_obj_t* parent,const char* text,int px,int py,int width,int height,
                     unsigned kind,unsigned idx=0,lv_obj_t** textLabel=nullptr) {
        auto* o=panel(parent,px,py,width,height,0x1F3449,0x3A526A,12);
        lv_obj_set_style_bg_color(o,color(0x166B84),LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(o,color(0x23536D),LV_STATE_PRESSED);
        auto* l=label(o,text,0,(height-38)/2,width,38,small_,0xF1F5F9,true);
        if (textLabel) *textLabel=l;
        bind(o,kind,idx);
        return o;
    }
    uint32_t accent(unsigned channel) const {
        const auto* host=model_.selectedHost();
        const pad_telemetry::Identity unknown{};
        return metricColor(channel,host?host->frame.cpu:unknown,host?host->frame.gpu:unknown);
    }
    uint32_t shownColors_[8]{};
    void metric(unsigned channel,int col,int row) {
        auto* box=panel(root_,32+col*350,156+row*350,334,334,0x111F30);
        card_[channel]=box;
        lv_obj_set_style_bg_color(box,color(0x20405A),LV_STATE_PRESSED);
        label(box,CHANNELS[channel],14,18,306,42,small_,0xB5C5D8,true);
        auto* a=lv_arc_create(box); arc_[channel]=a;
        rect(a,54,68,226,226);
        lv_arc_set_bg_angles(a,0,270); lv_arc_set_rotation(a,135);
        lv_arc_set_range(a,0,pcstats_units::isTemperature(channel)?1200:1000);
        lv_arc_set_value(a,0);
        lv_obj_set_style_arc_width(a,x(15),LV_PART_MAIN);
        lv_obj_set_style_arc_width(a,x(15),LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(a,color(0x283B4F),LV_PART_MAIN);
        lv_obj_set_style_arc_color(a,color(accent(channel)),LV_PART_INDICATOR);
        lv_obj_remove_style(a,nullptr,LV_PART_KNOB);
        lv_obj_remove_flag(a,LV_OBJ_FLAG_CLICKABLE);
        values_[channel]=label(box,"--",12,143,310,64,valueFont_,0xF1F5F9,true);
        hints_[channel]=label(box,"View history",10,290,314,34,small_,0x8CA4BF,true);
        bind(box,OPEN_GRAPH,channel);
    }
    void createGraph() {
        graph_=panel(root_,0,0,1920,1080,0x0A1422,0x0A1422,0);
        button(graph_,"Back",32,28,150,65,BACK);
        graphTitle_=label(graph_,"History",212,24,1300,72,titleFont_);
        graphValue_=label(graph_,"--",40,116,900,70,valueFont_);
        graphStats_=label(graph_,"",930,130,940,56,small_,0xA7BACF);
        for(unsigned i=0;i<6;++i)
            ranges_[i]=button(graph_,GRAPH_LABELS[i],40+308*i,220,292,72,RANGE,i);
        chart_=lv_chart_create(graph_);
        rect(chart_,150,332,1720,620);
        lv_obj_set_style_bg_color(chart_,color(0x111F30),0);
        lv_obj_set_style_border_color(chart_,color(0x354B62),0);
        lv_obj_set_style_border_width(chart_,1,0);
        lv_obj_set_style_pad_all(chart_,0,0);
        lv_obj_set_style_line_color(chart_,color(0x33465D),LV_PART_MAIN);
        lv_obj_set_style_line_width(chart_,x(3),LV_PART_ITEMS);
        lv_obj_set_style_width(chart_,0,LV_PART_INDICATOR);
        lv_obj_set_style_height(chart_,0,LV_PART_INDICATOR);
        lv_obj_remove_flag(chart_,LV_OBJ_FLAG_SCROLLABLE);
        lv_chart_set_type(chart_,LV_CHART_TYPE_LINE);
        lv_chart_set_point_count(chart_,GRAPH_POINTS);
        lv_chart_set_div_line_count(chart_,5,7);
        series_=lv_chart_add_series(chart_,color(accent(0)),LV_CHART_AXIS_PRIMARY_Y);
        graphMax_=label(graph_,"",16,322,130,52,small_,0x9CB1C7,true);
        graphMid_=label(graph_,"",16,619,130,52,small_,0x9CB1C7,true);
        graphMin_=label(graph_,"",16,915,130,52,small_,0x9CB1C7,true);
        graphTime_=label(graph_,"",152,972,1000,50,heading_,0x9CB1C7);
        label(graph_,"Now",1700,972,170,50,heading_,0x9CB1C7,true);
        visible(graph_,false);
    }
    void action(unsigned kind,unsigned idx) {
        switch(kind) {
        case SELECT: model_.select(page_*kHostsPerPage+idx); break;
        case OPEN_GRAPH: channel_=idx; graphOpen_=true; visible(graph_,true); break;
        case BACK: graphOpen_=false; visible(graph_,false); break;
        case RANGE: range_=idx; break;
        case PREV: if(page_) --page_; break;
        case NEXT: if((page_+1)*kHostsPerPage<model_.hosts().count()) ++page_; break;
        case SETTINGS: if(openSettings_) openSettings_(settingsContext_); break;
        case RECORDING: if(openRecording_) openRecording_(recordingContext_); break;
        case UNIT:
            unit_=unit_==pcstats_units::TemperatureUnit::Celsius ?
                pcstats_units::TemperatureUnit::Fahrenheit : pcstats_units::TemperatureUnit::Celsius;
            break;
        }
        dirty_=true;
    }
    void format(CString& s,unsigned channel,int32_t value) const {
        if (value==NO_POINT) { s.Format("--"); return; }
        if (pcstats_units::isTemperature(channel))
            s.Format("%u.%u %c",unsigned(value)/10,unsigned(value)%10,pcstats_units::symbol(unit_));
        else s.Format("%u.%u%%",unsigned(value)/10,unsigned(value)%10);
    }
    void graph(uint32_t now,const pcstats_net::Host* live) {
        if(!series_) return;
        const auto* host=model_.selectedHost();
        CString s;
        s.Format("%s  |  %s",host?host->frame.name:"No computer",CHANNELS[channel_]);
        set(graphTitle_,s);
        int32_t raw=live && (live->frame.sample.valid&(1u<<channel_)) ?
            displayed(channel_,live->frame.sample.values[channel_],unit_) : NO_POINT;
        format(s,channel_,raw);
        if (live && channel_>=6 && (live->frame.faults&(1u<<(channel_-6)))) s.Format("FAULT");
        set(graphValue_,s);
        for(unsigned i=0;i<6;++i) selected(ranges_[i],i==range_);
        int32_t points[GRAPH_POINTS];
        const auto result=makeGraph(model_.history(),channel_,now,GRAPH_RANGES[range_],unit_,points,GRAPH_POINTS);
        lv_chart_set_axis_range(chart_,LV_CHART_AXIS_PRIMARY_Y,result.minimum,result.maximum);
        lv_chart_set_series_color(chart_,series_,color(accent(channel_)));
        // LVGL 9 uses signed 32-bit Y values; the API's gap sentinel is mapped explicitly.
        auto* data=lv_chart_get_series_y_array(chart_,series_);
        for(unsigned i=0;i<GRAPH_POINTS;++i) data[i]=points[i]==NO_POINT?LV_CHART_POINT_NONE:points[i];
        lv_chart_refresh(chart_);
        format(s,channel_,result.maximum); set(graphMax_,s);
        format(s,channel_,(result.minimum+result.maximum)/2); set(graphMid_,s);
        format(s,channel_,result.minimum); set(graphMin_,s);
        CString peak; format(peak,channel_,result.peak);
        s.Format("%u valid samples   |   Peak %s",result.samples,static_cast<const char*>(peak));
        set(graphStats_,s);
        s.Format("%s ago",GRAPH_LABELS[range_]); set(graphTime_,s);
    }
public:
    Dashboard(Model& model,unsigned width,unsigned height):model_(model),w_(width),h_(height) {
        const bool full=w_>=1600&&h_>=900;
        const bool mid=w_>=1152&&h_>=640;
        small_=full?&lv_font_montserrat_24:mid?&lv_font_montserrat_18:&lv_font_montserrat_12;
        heading_=full?&lv_font_montserrat_32:mid?&lv_font_montserrat_24:&lv_font_montserrat_14;
        valueFont_=full?&lv_font_montserrat_48:mid?&lv_font_montserrat_32:&lv_font_montserrat_18;
        titleFont_=full?&lv_font_montserrat_40:mid?&lv_font_montserrat_28:&lv_font_montserrat_16;
        // Keep Circle's LVGL display and cursor; never clean or replace its screen.
        root_=panel(lv_screen_active(),0,0,1920,1080,0x0A1422,0x0A1422,0);
        name_=label(root_,"Waiting for PC Stats",32,23,775,76,titleFont_);
        connection_=label(root_,"Connecting",34,100,1080,40,small_,0x9CB1C7);
        button(root_,"Network",830,36,185,76,SETTINGS);
        button(root_,"Logging",1025,36,185,76,RECORDING);
        button(root_,"C / F",1230,36,180,76,UNIT,0,&unitLabel_);
        metric(0,0,0); metric(1,1,0); metric(4,2,0); metric(6,3,0);
        metric(2,0,1); metric(3,1,1); metric(5,2,1); metric(7,3,1);
        cpu_=label(root_,"CPU: --",34,876,1390,42,heading_);
        gpu_=label(root_,"GPU: --",34,922,1390,42,heading_);
        network_=label(root_,"RX --  |  TX --",34,972,1390,36,small_,0xB7CBE1);
        diagnostics_=label(root_,"",34,1019,1390,39,small_,0x8CA4BF);
        auto* sidebar=panel(root_,1450,24,438,1032,0x111F30);
        label(sidebar,"Computers",20,22,398,52,heading_);
        pageLabel_=label(sidebar,"0 discovered",20,79,398,39,small_,0x9CB1C7);
        for(unsigned i=0;i<kHostsPerPage;++i) {
            auto* o=panel(sidebar,16,127+i*91,406,80,0x1B2C40,0x31465C,10);
            hostButtons_[i]=o;
            lv_obj_set_style_bg_color(o,color(0x12627B),LV_STATE_CHECKED);
            lv_obj_set_style_bg_color(o,color(0x23536D),LV_STATE_PRESSED);
            hostNames_[i]=label(o,"",12,6,382,35,small_);
            hostStatus_[i]=label(o,"",12,43,382,30,small_,0x9CB1C7);
            bind(o,SELECT,i); visible(o,false);
        }
        button(sidebar,"Previous",16,870,194,67,PREV);
        button(sidebar,"Next",228,870,194,67,NEXT);
        capacity_=label(sidebar,"",16,949,406,40,small_,0x8CA4BF);
        recordStatus_=label(sidebar,"SD: --",16,989,406,37,small_,0x8CA4BF);
        createGraph();
    }
    bool fahrenheit() const { return unit_==pcstats_units::TemperatureUnit::Fahrenheit; }
    void setFahrenheit(bool f) { unit_=f?pcstats_units::TemperatureUnit::Fahrenheit:pcstats_units::TemperatureUnit::Celsius; dirty_=true; }
    void setSettingsCallback(void(*cb)(void*),void* ctx) { openSettings_=cb; settingsContext_=ctx; }
    void setRecordingCallback(void(*cb)(void*),void* ctx){openRecording_=cb;recordingContext_=ctx;}
    void setRecordingStatus(const char* s){set(recordStatus_,s);}
    void update(uint32_t now,const char* status,const char* ip,unsigned socketErrors,size_t historyCapacity) {
        if(!dirty_ && uint32_t(now-last_)<1000) return;
        dirty_=false; last_=now;
        CString line;
        const auto* host=model_.selectedHost();
        const auto* live=model_.liveHost(now);
        set(name_,host?host->frame.name:"Waiting for PC Stats");
        line.Format("%s  |  %s  |  %ux%u",status,ip,w_,h_);
        set(connection_,line);
        line.Format("%c  /  %c",pcstats_units::symbol(unit_),unit_==pcstats_units::TemperatureUnit::Celsius?'F':'C');
        set(unitLabel_,line);
        if(graphOpen_) { graph(now,live); return; }
        for(unsigned c=0;c<8;++c) {
            const bool valid=live && (live->frame.sample.valid&(1u<<c));
            const bool fault=live && c>=6 && (live->frame.faults&(1u<<(c-6)));
            const unsigned raw=valid?live->frame.sample.values[c]:0;
            format(line,c,valid?displayed(c,uint16_t(raw),unit_):NO_POINT);
            if(fault) line.Format("FAULT");
            set(values_[c],line);
            // Raw arc extent is independent of display temperature units.
            const unsigned high=pcstats_units::isTemperature(c)?1200:1000;
            lv_arc_set_value(arc_[c],raw>high?high:raw);
            const uint32_t tint=fault?0xF06464:valid?accent(c):0x536070;
            if(shownColors_[c]!=tint) {
                lv_obj_set_style_arc_color(arc_[c],color(tint),LV_PART_INDICATOR);
                shownColors_[c]=tint;
            }
            set(hints_[c],fault?"Sensor fault - history":!live?"No live data - history":valid?"View history":"No sensor - history");
        }
        line.Format("CPU: %s",host&&host->frame.cpu.name[0]?host->frame.cpu.name:"--"); set(cpu_,line);
        lv_obj_set_style_text_color(cpu_,color(accent(0)),0);
        line.Format("GPU: %s",host&&host->frame.gpu.name[0]?host->frame.gpu.name:"--"); set(gpu_,line);
        lv_obj_set_style_text_color(gpu_,color(accent(2)),0);
        CString rx,tx;
        if(live&&live->frame.downValid) rx.Format("%u KiB/s",live->frame.down); else rx.Format("--");
        if(live&&live->frame.upValid) tx.Format("%u KiB/s",live->frame.up); else tx.Format("--");
        line.Format("RX %s   |   TX %s",static_cast<const char*>(rx),static_cast<const char*>(tx)); set(network_,line);
        line.Format("%s  |  Packets %u  |  Gaps %u  |  Rejected %u  |  Errors %u  |  v0.1.0-preview.5",
            live?"LIVE":host?"STALE":"WAITING",host?host->packets:0,host?host->gaps:0,
            model_.hosts().rejected+model_.malformed(),socketErrors);
        set(diagnostics_,line);
        const unsigned count=model_.hosts().count();
        line.Format("%u discovered  |  Page %u / %u",count,page_+1,count?(count+kHostsPerPage-1)/kHostsPerPage:1);
        set(pageLabel_,line);
        for(unsigned i=0;i<kHostsPerPage;++i) {
            const unsigned index=page_*kHostsPerPage+i;
            visible(hostButtons_[i],index<count);
            if(index>=count) continue;
            const auto& h=model_.hosts().at(index);
            set(hostNames_[i],h.frame.name);
            line.Format("%s  |  ID %s",h.live(now)?"Live":"Stale",h.frame.id+26);
            set(hostStatus_[i],line);
            selected(hostButtons_[i],int(index)==model_.selected());
        }
        line.Format("%s  |  %u samples",historyCapacity==pcstats::HISTORY_CAPACITY?"12h RAM":historyCapacity?"1h RAM":"No history",unsigned(model_.history().size()));
        set(capacity_,line);
    }
};
} // namespace pcstats_pi
