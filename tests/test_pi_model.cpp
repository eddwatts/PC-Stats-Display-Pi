#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include "pi_model.h"
using namespace pcstats_pi;
std::string packet(unsigned id, unsigned seq, unsigned temp, const char* name="TEST-PC") {
    char text[768];
    int n=std::snprintf(text,sizeof(text),
        "{\"v\":1,\"id\":\"%032x\",\"session\":\"0123456789abcdef\","
        "\"seq\":%u,\"utc_ms\":null,\"name\":\"%s\",\"cpu\":\"CPU\",\"gpu\":\"GPU\","
        "\"cv\":0,\"gv\":0,\"values\":[%u,550,null,900,500,null,null,412],"
        "\"faults\":1,\"down_kib_s\":0,\"up_kib_s\":null}",id,seq,name,temp);
    assert(n>0 && size_t(n)<sizeof(text));return text;
}
bool receive(Model& m,unsigned id,unsigned seq,unsigned temp,uint32_t now,uint32_t ip) {
    auto s=packet(id,seq,temp);return m.receive(s.data(),s.size(),now,ip);
}
int main() {
    pcstats::HistoryEntry buf[16*pcstats_net::MAX_HOSTS]{};
    Model model(buf,16);
    assert(model.selected()==-1 && !model.liveHost(0));
    assert(!model.receive("bad",3,0,1) && model.malformed()==1);
    std::string oversized(769,'x');
    assert(!model.receive(oversized.data(),oversized.size(),0,1));
    assert(receive(model,1,1,510,1000,1));
    assert(model.selected()==0 && model.liveHost(1000));
    assert(model.history().size()==1 && model.history().at(0).values[0]==510);
    assert(receive(model,2,1,900,1100,2)); // same friendly name, different ID
    assert(model.hosts().count()==2 && model.selected()==0 && model.history().size()==1);
    assert(!receive(model,1,1,800,1200,1));
    assert(!receive(model,1,2,800,1200,3)); // duplicate ID from another live IP
    assert(receive(model,1,3,520,2000,1));
    assert(model.hosts().at(0).gaps==1 && model.history().size()==2);
    assert(!model.liveHost(8000));
    assert(receive(model,2,2,910,8000,2));
    assert(model.selected()==0 && !model.liveHost(8000)); // no silent switching
    assert(model.select(1) && model.history().size()==2 && model.liveHost(8000));
    assert(receive(model,2,3,920,9000,2));
    assert(model.history().size()==3 && model.history().at(2).values[0]==920);
    assert(model.historyAt(0).size()==2 && model.historyAt(0).at(1).values[0]==520);
    assert(!model.select(2) && model.selected()==1);
    assert(model.select(0) && model.history().size()==2);
    assert(model.select(1) && model.history().size()==3);
    model.tick(9000+pcstats::HISTORY_WINDOW_MS+1);
    assert(model.history().size()==0 && model.historyAt(0).size()==0);
    Model wrap(buf,16);
    assert(receive(wrap,3,1,500,0xffffff00u,3));
    assert(wrap.liveHost(0x100u));
    assert(!wrap.liveHost(0xffffff00u+6000u));
    Model low(nullptr,0);
    assert(receive(low,1,1,500,0,1) && low.liveHost(0) && !low.history().ready());
    Model preferred(nullptr,0);
    preferred.setPreferred("00000000000000000000000000000002");
    assert(receive(preferred,1,1,500,0,1)&&preferred.selected()==0);
    assert(receive(preferred,2,1,500,1000,2)&&preferred.selected()==1);
    assert(preferred.select(0));
    assert(receive(preferred,2,2,510,2000,2)&&preferred.selected()==0);
    std::puts("Pi portable model tests passed");
}
