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
    pcstats::History history_{};
    pcstats::HistoryEntry* storage_;
    size_t capacity_;
    int selected_ = -1;
    uint32_t malformed_ = 0;
public:
    Model(pcstats::HistoryEntry* storage, size_t capacity)
      : storage_(storage), capacity_(capacity) { history_.attach(storage_,capacity_); }
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;
    const pcstats_net::Directory& hosts() const { return hosts_; }
    const pcstats::History& history() const { return history_; }
    int selected() const { return selected_; }
    uint32_t malformed() const { return malformed_; }
    bool select(unsigned index) {
        if (index >= hosts_.count()) return false;
        if (selected_ != int(index)) {
            selected_ = int(index);
            // Never mix samples from different machines.
            history_.attach(storage_,capacity_);
        }
        return true;
    }
    bool receive(const char* bytes, size_t length, uint32_t now, uint32_t ip) {
        pcstats_net::Frame frame{};
        if (!pcstats_net::decode(bytes,length,frame)) {
            ++malformed_;
            return false;
        }
        const int index = hosts_.receive(frame,now,ip);
        if (index < 0) return false;
        if (selected_ < 0) select(unsigned(index));
        if (selected_ == index) history_.record(frame.sample,now);
        return true;
    }
    void tick(uint32_t now) { history_.expire(now); }
    const pcstats_net::Host* selectedHost() const {
        return selected_ < 0 ? nullptr : &hosts_.at(unsigned(selected_));
    }
    const pcstats_net::Host* liveHost(uint32_t now) const {
        const auto* h = selectedHost();
        return h && h->live(now) ? h : nullptr;
    }
};
} // namespace pcstats_pi
