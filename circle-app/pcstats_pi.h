#pragma once
// Circle-only adapter; boot and network initialization come from the upstream
// Circle TCP sample. No LVGL, filesystem, Wi-Fi or write-to-SD code in preview 1.
#include <circle/screen.h>
#include <circle/timer.h>
#include <circle/sched/scheduler.h>
#include <circle/net/netsubsystem.h>
#include <circle/net/netconfig.h>
#include <circle/net/socket.h>
#include <circle/net/in.h>
#include <circle/net/ipaddress.h>
#include <circle/string.h>
#include "core/pi_model.h"
#include "core/temperature_units.h"

namespace pcstats_pi {
inline void print(CScreenDevice& screen,const char* s) {
    screen.Write(s,strlen(s));
}
inline void print(CScreenDevice& screen,const CString& s) {
    print(screen,static_cast<const char*>(s));
}
inline uint32_t millis(CTimer& timer) {
    // Circle's GetTicks is a 100 Hz uptime counter; wrap arithmetic here
    // deliberately matches the ESP32 protocol's 32-bit millisecond clock.
    return uint32_t(timer.GetTicks()) * 10u;
}
inline uint32_t addressKey(const CIPAddress& ip) {
    const u8* b = ip.Get();
    return (uint32_t(b[0])<<24) | (uint32_t(b[1])<<16)
           | (uint32_t(b[2])<<8) | uint32_t(b[3]);
}
inline void render(CScreenDevice& screen, const Model& model,
                   uint32_t now, const CIPAddress* ownIp,
                   uint32_t socketErrors) {
    // Clear once per second, not per packet. Fixed plain-text diagnostics.
    print(screen,"\033[H\033[2J\033[H");
    print(screen,"PC Stats Display Pi | 0.1.0-preview.1\n"
                 "Ethernet / HDMI bring-up - RAM history only\n"
                 "Listening: 239.255.77.77:47777\n");
    CString line;
    line.Format("Framebuffer: %u x %u\n",screen.GetWidth(),screen.GetHeight());
    print(screen,line);
    if (ownIp) {
        const u8* b=ownIp->Get();
        line.Format("IP: %u.%u.%u.%u\n",unsigned(b[0]),unsigned(b[1]),unsigned(b[2]),unsigned(b[3]));
        print(screen,line);
    }
    line.Format("Hosts: %u   Invalid: %u   Rejected: %u   Socket errors: %u\n",
                model.hosts().count(),model.malformed(),model.hosts().rejected,socketErrors);
    print(screen,line);
    const auto* selected = model.selectedHost();
    const auto* live = model.liveHost(now);
    if (!selected) {
        print(screen,"\nWaiting for PC Stats Sensor Service...\n"
                     "Check Ethernet and multicast (same LAN).\n");
    } else {
        line.Format("\nSelected: %s [%s]\n",selected->frame.name,live?"LIVE":"STALE");
        print(screen,line);
        line.Format("Packets: %u   Sequence gaps: %u   History samples: %u\n",
                    selected->packets,selected->gaps,unsigned(model.history().size()));
        print(screen,line);
        if (live) {
            line.Format("CPU: %s\nGPU: %s\n",live->frame.cpu.name,live->frame.gpu.name);
            print(screen,line);
            const char* labels[]={"CPU TEMP","CPU LOAD","GPU TEMP","GPU LOAD",
                                  "RAM LOAD","VRAM LOAD","CABLE 1","CABLE 2"};
            for (unsigned i=0;i<8;++i) {
                // Current wire protocol stores all values in tenths.
                if (i>=6 && (live->frame.faults & (1u<<(i-6)))) {
                    line.Format("%s: FAULT\n",labels[i]);
                } else if (!(live->frame.sample.valid & (1u<<i))) {
                    line.Format("%s: --\n",labels[i]);
                } else {
                    unsigned t=live->frame.sample.values[i];
                    line.Format("%s: %u.%u%s\n",labels[i],t/10u,t%10u,
                        pcstats_units::isTemperature(i)?" C":"%");
                }
                print(screen,line);
            }
            if (live->frame.downValid) {
                line.Format("RX: %u KiB/s\n",live->frame.down);
                print(screen,line);
            }
            if (live->frame.upValid) {
                line.Format("TX: %u KiB/s\n",live->frame.up);
                print(screen,line);
            }
        } else {
            print(screen,"Telemetry unavailable (6 s timeout).\n"
                         "Waiting for this machine; not changing selection.\n");
        }
    }
    print(screen,"\nDiscovered PCs (first 8):\n");
    for (unsigned i=0;i<model.hosts().count() && i<8;++i) {
        const auto& h=model.hosts().at(i);
        line.Format("%s %s (%s)\n",int(i)==model.selected()?">":" ",
                    h.frame.name,h.live(now)?"live":"stale");
        print(screen,line);
    }
}
[[noreturn]] inline void run(CNetSubSystem& net, CScreenDevice& screen,
                             CTimer& timer, CScheduler& scheduler) {
    static pcstats::HistoryEntry records[pcstats::HISTORY_CAPACITY];
    static Model model(records,pcstats::HISTORY_CAPACITY);
    CIPAddress group(TELEMETRY_GROUP);
    uint32_t socketErrors=0;
    for (;;) {
        CSocket socket(&net,IPPROTO_UDP);
        if (socket.Bind(TELEMETRY_PORT)<0 || socket.SetOptionAddMembership(group)<0) {
            print(screen,"\033[H\033[2J\033[HPC Stats Display Pi\n"
                         "UDP bind or multicast join failed; retrying...\n");
            scheduler.MsSleep(2000);
            continue;
        }
        char packet[2048]; // whole Ethernet frame, never parse a truncated datagram
        uint32_t lastDraw=millis(timer)-1000u;
        for (;;) {
            bool socketFailed=false;
            for (unsigned i=0;i<32;++i) {
                CIPAddress source;
                u16 port=0;
                const int n=socket.ReceiveFrom(packet,sizeof(packet),MSG_DONTWAIT,&source,&port);
                if (n<0) { ++socketErrors; socketFailed=true; break; }
                if (n==0) break;
                if (unsigned(n)<=sizeof(packet))
                    model.receive(packet,unsigned(n),millis(timer),addressKey(source));
            }
            const uint32_t now=millis(timer);
            model.tick(now);
            if (uint32_t(now-lastDraw)>=1000u) {
                render(screen,model,now,net.GetConfig()->GetIPAddress(),socketErrors);
                lastDraw=now;
            }
            if (socketFailed) { scheduler.MsSleep(1000); break; }
            // Circle network tasks must run even during a busy multicast burst.
            scheduler.MsSleep(10);
        }
    }
}
} // namespace pcstats_pi
