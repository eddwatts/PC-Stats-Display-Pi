#pragma once
#include "net_protocol.h"
#include "history.h"

namespace pcstats_pi {
constexpr uint16_t TELEMETRY_PORT = 47777;
constexpr uint8_t TELEMETRY_GROUP[] = {239,255,77,77};

// Portable model: no Arduino, USB stack, files, networking or display API.
// Each live directory entry is keyed by machine ID, not the friendly name.
class Model {
    pcstats_net::Directory hosts_{};
    pcstats::History histories_[pcstats_net::MAX_HOSTS]{};
    pcstats::History empty_{};
    int selected_ = -1, lastAccepted_ = -1;
    char preferred_[33]{};
    uint32_t malformed_ = 0;
public:
    // Caller supplies MAX_HOSTS contiguous rings, capacity entries each.
    Model(pcstats::HistoryEntry* storage, size_t capacity) {
        if (storage && capacity)
            for (unsigned i=0; i<pcstats_net::MAX_HOSTS; ++i)
                histories_[i].attach(storage + i*capacity, capacity);
    }
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;
    const pcstats_net::Directory& hosts() const { return hosts_; }
    const pcstats::History& history() const { return selected_<0 ? empty_ : histories_[selected_]; }
    const pcstats::History& historyAt(unsigned i) const { return i<hosts_.count() ? histories_[i] : empty_; }
    int selected() const { return selected_; }
    int lastAccepted() const { return lastAccepted_; }
    uint32_t malformed() const { return malformed_; }
    void setPreferred(const char* id) {
        if(id && strlen(id)==32) memcpy(preferred_,id,33); else preferred_[0]=0;
    }
    const char* preferred() const { return preferred_; }
    bool select(unsigned index) {
        if (index >= hosts_.count()) return false;
        selected_ = int(index);
        setPreferred(hosts_.at(index).frame.id);
        return true;
    }
    bool receive(const char* bytes, size_t length, uint32_t now, uint32_t ip) {
        lastAccepted_=-1;
        pcstats_net::Frame frame{};
        if (!pcstats_net::decode(bytes,length,frame)) {
            ++malformed_;
            return false;
        }
        const int index = hosts_.receive(frame,now,ip);
        if (index < 0) return false;
        lastAccepted_=index;
        if (selected_ < 0 || (preferred_[0] && !strcmp(preferred_,frame.id))) selected_=index;
        histories_[index].record(frame.sample,now);
        return true;
    }
    void tick(uint32_t now) { for (unsigned i=0; i<hosts_.count(); ++i) histories_[i].expire(now); }
    const pcstats_net::Host* selectedHost() const {
        return selected_ < 0 ? nullptr : &hosts_.at(unsigned(selected_));
    }
    const pcstats_net::Host* liveHost(uint32_t now) const {
        const auto* h = selectedHost();
        return h && h->live(now) ? h : nullptr;
    }
};
} // namespace pcstats_pi
