#pragma once
#include <circle/screen.h>
#include <circle/timer.h>
#include <circle/sched/scheduler.h>
#include <circle/net/netsubsystem.h>
#include <circle/net/netconfig.h>
#include <circle/net/socket.h>
#include <circle/net/in.h>
#include <circle/net/ipaddress.h>
#include <circle/net/ntpdaemon.h>
#include <circle/netdevice.h>
#include <circle/usb/usbhcidevice.h>
#include <circle/logger.h>
#include <circle/serial.h>
#include <circle/string.h>
#include <circle/startup.h>
#include <circle/bcmrandom.h>
#include <SDCard/emmc.h>
#include <fatfs/ff.h>
#include <wlan/bcm4343.h>
#include <wlan/hostap/wpa_supplicant/wpasupplicant.h>
#include <stdlib.h>
#include <lvgl/lvgl.h>
#include "core/pi_model.h"
#include "dashboard.h"
#include "settings_store.h"
#include "network_ui.h"
#include "usb_keyboard.h"
#include "sd_recording.h"
#include "recording_ui.h"
#include "web_store.h"
#include "web_server.h"
#include "touch_input.h"
#ifdef PCSTATS_DSI
#include <circle/input/rpitouchscreen.h>
#endif

// Pinned hostap src/crypto/sha1.h; link the same implementation used by WPA.
extern "C" int pbkdf2_sha1(const char*,const uint8_t*,size_t,int,uint8_t*,size_t);

namespace pcstats_pi {
inline uint32_t millis(CTimer& timer) { return uint32_t(timer.GetTicks())*10u; }
inline uint64_t ntpMillis(CTimer& timer) {
    unsigned seconds=0,micros=0;
    if(!timer.GetUniversalTime(&seconds,&micros))return 0;
    const uint64_t epoch=uint64_t(seconds)*1000u+micros/1000u;
    return validEpoch(epoch)?epoch:0;
}
inline uint32_t addressKey(const CIPAddress& ip) {
    const u8* b=ip.Get();
    return (uint32_t(b[0])<<24)|(uint32_t(b[1])<<16)|(uint32_t(b[2])<<8)|uint32_t(b[3]);
}
inline bool ethernetLink() {
    auto* dev=CNetDevice::GetNetDevice(NetDeviceTypeEthernet);
    return dev && dev->IsLinkUp();
}
class Wireless {
    bool sd_;
    bool attempted_=false,ready_=false,scanning_=false;
    CBcm4343Device* device_=nullptr;
    uint32_t started_=0;
public:
    ScanList results;
    explicit Wireless(bool sd):sd_(sd){}
    bool init() {
        if(attempted_) return ready_;
        attempted_=true;
        if(!sd_) return false;
        device_=new CBcm4343Device("SD:/firmware/");
        ready_=device_ && device_->Initialize();
        return ready_;
    }
    bool scanning() const { return scanning_; }
    bool startScan(const char* country,uint32_t now) {
        if(scanning_||!validCountry(country)||!init()) return false;
        // Do not scan concurrently with a running supplicant: both consume the same queue.
        results.clear();
        if(!device_->Control("country %s",country)||!device_->Control("escan 5")) return false;
        started_=now; scanning_=true; return true;
    }
    bool scanStep(uint32_t now) {
        if(!scanning_) return false;
        const bool done=uint32_t(now-started_)>=3500;
        if(done) device_->Control("escan 0");
        uint8_t buf[FRAME_BUFFER_SIZE]; unsigned length=0;
        for(unsigned i=0;i<32&&device_->ReceiveScanResult(buf,&length);++i)
            if(length<=sizeof(buf)) results.ingest(buf,length);
        if(done) scanning_=false;
        return done;
    }
};

[[noreturn]] inline void run(CScreenDevice& screen,CTimer& timer,CScheduler& scheduler,
                             CUSBHCIDevice& usb,CLogger& logger,CSerialDevice& serial,CEMMCDevice& emmc) {
    logger.SetNewTarget(&serial);
    if(screen.GetWidth()<320||screen.GetHeight()<272){
        const char message[]="\nPC Stats Display Pi: select a framebuffer of at least 320x272.\n";
        screen.Write(message,sizeof(message)-1);
        for(;;)scheduler.MsSleep(1000);
    }
    static CLVGL gui(&screen);
    if(!gui.Initialize()) {
        const char error[]="\nPC Stats Display Pi: LVGL initialization failed.\n";
        screen.Write(error,sizeof(error)-1);
        for(;;) scheduler.MsSleep(1000);
    }
    size_t capacity=pcstats::HISTORY_CAPACITY;
    auto* records=static_cast<pcstats::HistoryEntry*>(
        malloc(pcstats_net::MAX_HOSTS*capacity*sizeof(pcstats::HistoryEntry)));
    if(!records) {
        capacity=3601;
        records=static_cast<pcstats::HistoryEntry*>(malloc(pcstats_net::MAX_HOSTS*capacity*sizeof(pcstats::HistoryEntry)));
        if(!records) capacity=0;
    }
    static Model model(records,capacity);
    static Dashboard dashboard(model,screen.GetWidth(),screen.GetHeight());
    dashboard.update(millis(timer),"Loading settings","--",0,capacity);
    gui.Update(usb.UpdatePlugAndPlay());
    static FATFS filesystem;
    const bool mounted=emmc.Initialize() && f_mount(&filesystem,"SD:",1)==FR_OK;
    SettingsStore store(mounted);
    Settings settings;
    store.load(settings);
    model.setPreferred(settings.preferred);
    dashboard.setFahrenheit(settings.fahrenheit);
    Wireless wireless(mounted);
    WebSettings webSettings;
    WebStore webStore(mounted);
    webStore.load(webSettings);
    uint32_t webRevision=0;
    static WebStorage webStorage(mounted);
    WebServer* webServer=nullptr;
    NetworkUI setup(settings,wireless.results,screen.GetWidth(),screen.GetHeight(),&webSettings);
    dashboard.setSettingsCallback(NetworkUI::openCallback,&setup);
    static UsbKeyboardInput keyboardInput;
    static Recorder recorder; // 16 bounded queues, permanent RAM (not kernel stack)
    SdRecording recordingSd(mounted);
    RecordingStore recordingStore(mounted);
    RecordingSettings recordingSettings;
    recordingStore.load(recordingSettings);
    RecordingUI recordingUI(recordingSettings,model,mounted,screen.GetWidth(),screen.GetHeight());
    dashboard.setRecordingCallback(RecordingUI::openCallback,&recordingUI);
#ifdef PCSTATS_DSI
    // Pi 3B original 800x480 firmware-backed DSI panel only. USB touch is
    // discovered independently. Failure must never prevent HDMI/mouse boot.
    static CRPiTouchScreen officialTouch;
    if(!CDeviceNameService::Get()->GetDevice("touch1",FALSE))officialTouch.Initialize();
#endif
    static TouchInput touch(screen,mounted);
    dashboard.setTouchCallback(TouchInput::openCallback,&touch);
    touch.poll(true,millis(timer));
    // Wait briefly for Pi 3B USB Ethernet link negotiation, not DHCP. Auto
    // chooses a SINGLE network device at boot; Circle's net stack is a singleton.
    if(settings.mode==NetMode::Auto&&hasWifi(settings)&&!ethernetLink()) {
        const uint32_t start=millis(timer);
        while(!ethernetLink()&&uint32_t(millis(timer)-start)<2000) {
            dashboard.update(millis(timer),"Checking Ethernet link","--",0,capacity);
            const bool plug=usb.UpdatePlugAndPlay();touch.poll(plug,millis(timer));gui.Update(plug);scheduler.MsSleep(50);
        }
    }
    bool wifi=chooseWifi(settings,ethernetLink());
    bool supplicantActive=false;
    CNetSubSystem* net=nullptr;
    const char* failure=nullptr;
    if(wifi&&hasWifi(settings)) {
        if(!wireless.init()||!store.wpa(settings)) {
            failure="Wi-Fi init/config failed";
            if(settings.mode==NetMode::Auto) wifi=false;
        } else {
            net=new CNetSubSystem(0,0,0,0,"pcstats-pi",NetDeviceTypeWLAN);
            if(net&&net->Initialize(FALSE)) {
                // Permanent lifetime (the process is only stopped by reboot).
                auto* supplicant=new CWPASupplicant("SD:/wpa_supplicant.conf");
                supplicantActive=supplicant&&supplicant->Initialize();
                if(!supplicantActive) failure="Wi-Fi supplicant failed";
            } else { net=nullptr; failure="Wi-Fi network init failed"; }
        }
    }
    if(!wifi) {
        if(CNetDevice::GetNetDevice(NetDeviceTypeEthernet)) {
            net=new CNetSubSystem(0,0,0,0,"pcstats-pi",NetDeviceTypeEthernet);
            if(!net||!net->Initialize(FALSE)) { net=nullptr; failure="Ethernet init failed"; }
        } else failure="No Ethernet device";
    } else if(!hasWifi(settings)) failure="Wi-Fi not configured";
    CIPAddress group(TELEMETRY_GROUP);
    CSocket* socket=nullptr;
    uint32_t errors=0,lastRetry=millis(timer)-1000;
    const uint32_t networkStart=millis(timer);
    uint32_t preferenceChanged=0;
    bool preferenceDirty=false,saveFailed=false;
    char packet[2048];
    CNTPDaemon* ntp=nullptr;
    bool rebootPending=false;uint32_t rebootStart=0;
    uint32_t lastRecordingUI=0;
    for(;;) {
        uint32_t now=millis(timer);
        const bool ready=net && net->IsRunning() && (!wifi||supplicantActive);
        // Circle's cooperative daemon performs DNS/NTP off the display's loop.
        // Circle Step51.1.1 takes exactly two constructor arguments.
        if(ready&&!ntp)ntp=new CNTPDaemon("pool.ntp.org",net);
        if(ready&&webSettings.enabled&&!webServer)webServer=new WebServer(*net,scheduler,timer,model,recorder,webSettings,webRevision,webStorage);
        const uint64_t clock=ntpMillis(timer);
        if(!ready&&socket) { delete socket; socket=nullptr; }
        if(ready&&!socket&&uint32_t(now-lastRetry)>=1000u) {
            lastRetry=now;
            socket=new CSocket(net,IPPROTO_UDP);
            if(!socket||socket->Bind(TELEMETRY_PORT)<0||socket->SetOptionAddMembership(group)<0) {
                delete socket; socket=nullptr; ++errors;
            }
        }
        if(socket) {
            for(unsigned i=0;i<32;++i) {
                CIPAddress source; u16 port=0;
                const int n=socket->ReceiveFrom(packet,sizeof(packet),MSG_DONTWAIT,&source,&port);
                if(n<0) { ++errors; delete socket; socket=nullptr; lastRetry=now; break; }
                if(n==0) break;
                if(unsigned(n)<=sizeof(packet)&&model.receive(packet,unsigned(n),millis(timer),addressKey(source))) {
                    const int accepted=model.lastAccepted();
                    if(mounted&&!rebootPending&&accepted>=0) {
                        const auto& f=model.hosts().at(unsigned(accepted)).frame;
                        const auto* displayed=model.selectedHost();
                        recorder.offer(unsigned(accepted),f,recordingSettings.wanted(f.id,displayed?displayed->frame.id:nullptr),
                            millis(timer),clock);
                    }
                }
            }
        }
        now=millis(timer); // reception may yield; never expire using an older timestamp
        model.tick(now);
        const auto* displayedPC=model.selectedHost();
        for(unsigned i=0;i<model.hosts().count();++i)
            if(!mounted||rebootPending||!recordingSettings.wanted(model.hosts().at(i).frame.id,displayedPC?displayedPC->frame.id:nullptr))
                recorder.disable(i);
        if(mounted&&!rebootPending)recorder.tick(now,clock);
        const auto recordingRequest=recordingUI.take();
        if(recordingRequest==RecordingUI::Request::Save) {
            const auto candidate=recordingUI.candidate();
            if(recordingStore.save(candidate)){
                recordingSettings=candidate;recorder.requestFlush();
                recordingUI.message("Saved. Changes apply immediately; previous buffers will finish writing.");
            }else recordingUI.message("SD settings write failed. Previous recording settings remain active.");
        }else if(recordingRequest==RecordingUI::Request::Flush) {
            recorder.requestFlush();
            recordingUI.message("Flush requested; check Buffered and Errors below.");
        }
        // Only explicit preferences and the first-ever selected PC are saved;
        // do not overwrite a missing preferred PC with a temporary fallback.
        if(!model.preferred()[0]&&model.selectedHost()) model.setPreferred(model.selectedHost()->frame.id);
        if(settings.fahrenheit!=dashboard.fahrenheit()||strcmp(settings.preferred,model.preferred())) {
            settings.fahrenheit=dashboard.fahrenheit();
            memcpy(settings.preferred,model.preferred(),33);
            preferenceChanged=now; preferenceDirty=true; saveFailed=false;
        }
        if(preferenceDirty&&uint32_t(now-preferenceChanged)>=2000) {
            saveFailed=!store.save(settings); preferenceDirty=false;
        }
        const auto request=setup.take();
        if(request==NetworkUI::Request::Scan) {
            if(supplicantActive) setup.scanMessage("Wi-Fi active: use manual SSID or restart in Ethernet mode to scan.");
            else if(wireless.scanning()) setup.scanMessage("Scanning...");
            else if(wireless.startScan(setup.scanCountry(),millis(timer))) setup.scanMessage("Scanning nearby 2.4 GHz networks...");
            else setup.scanMessage("Scan failed. Check country, SD card and WLAN firmware; enter SSID manually.");
        }
        if(wireless.scanStep(millis(timer))) {
            CString count; count.Format("%u networks found. Select one or enter SSID.",wireless.results.count());
            setup.scanMessage(count);
        }
        if(request==NetworkUI::Request::SaveWeb) {
            WebSettings candidate;char password[64]{};
            if(!store.available())setup.webMessage("SD unavailable: web settings cannot be saved.");
            else if(setup.webCandidate(candidate,password)){
                bool derived=true;
                if(password[0]){
                    CBcmRandomNumberGenerator random;
                    for(unsigned i=0;i<sizeof(candidate.salt);i+=4)write32(candidate.salt+i,random.GetNumber());
                    derived=pbkdf2_sha1(password,candidate.salt,sizeof(candidate.salt),4096,candidate.digest,sizeof(candidate.digest))==0;
                    candidate.configured=derived;
                }
                wipeSecret(password,sizeof(password));setup.clearWebPassword();
                if(!derived)setup.webMessage("Password derivation failed.");
                else if(!webStore.save(candidate))setup.webMessage("SD write failed. Previous web settings remain active.");
                else {webSettings=candidate;++webRevision;setup.webMessage(candidate.enabled?"Saved. Web login: admin, using your chosen password.":"Saved. Web access disabled.");}
            }
            wipeSecret(password,sizeof(password));
        }
        if(request==NetworkUI::Request::Save) {
            Settings candidate; char password[65]{};
            if(wireless.scanning()) setup.message("Wait until scan completes.");
            else if(!store.available()) setup.message("SD unavailable: settings cannot be saved.");
            else if(setup.candidate(candidate,password)) {
                setup.message("Saving settings...");
                gui.Update(usb.UpdatePlugAndPlay());
                const bool derived=!password[0]||strlen(password)==64||
                    pbkdf2_sha1(password,reinterpret_cast<const uint8_t*>(candidate.ssid),
                        strlen(candidate.ssid),4096,candidate.psk,32)==0;
                // Clear the transient password, including the LVGL text field.
                volatile char* wipe=password; for(unsigned i=0;i<sizeof(password);++i) wipe[i]=0;
                setup.clearPassword();
                if(!derived) setup.message("Password derivation failed. Try again.");
                else if(!store.save(candidate)) setup.message("Settings write failed. Not restarting.");
                else {
                    if(!hasWifi(candidate)) {
                        store.forgetGenerated();
                        // Replace the alternate older settings slot as well on Forget.
                        // FAT media does not guarantee secure erasure.
                        if(hasWifi(settings)) store.save(candidate);
                    }
                    settings=candidate;preferenceDirty=false;saveFailed=false;
                    recorder.requestFlush();rebootPending=true;rebootStart=millis(timer);
                    setup.message("Settings saved. Flushing SD recordings before restart...");
                }
            }
            volatile char* wipe=password; for(unsigned i=0;i<sizeof(password);++i) wipe[i]=0;
        }
        CString address;
        if(ready) {
            const u8* ip=net->GetConfig()->GetIPAddress()->Get();
            address.Format("%u.%u.%u.%u",unsigned(ip[0]),unsigned(ip[1]),unsigned(ip[2]),unsigned(ip[3]));
        } else address.Format("--");
        if(setup.opened()&&uint32_t(now-lastRecordingUI)>=1000)setup.webAddress(address);
        const char* state=socket?(wifi?"Wi-Fi / multicast":"Ethernet / multicast"):
            ready?"Multicast retry":failure?failure:wifi?
                (CWPASupplicant::IsConnected()?"Wi-Fi associated / DHCP":
                    uint32_t(now-networkStart)>=30000?"Wi-Fi not connected - check settings":"Wi-Fi connecting"):
                (ethernetLink()?"Ethernet / DHCP":"Ethernet cable disconnected");
        CString status;
        status.Format("%s%s",state,!mounted?" | SD unavailable":saveFailed?" | Save failed":"");
        if(!setup.opened()&&!recordingUI.opened()) dashboard.update(millis(timer),status,address,errors,capacity);
        if(uint32_t(now-lastRecordingUI)>=1000) {
            lastRecordingUI=now;
            CString sdStatus;
            if(!mounted)sdStatus.Format("SD unavailable");
            else if(recordingSettings.mode==RecordMode::Off)sdStatus.Format("SD off");
            else if(recorder.dropped()||recorder.errors())sdStatus.Format("SD: check Logging");
            else sdStatus.Format("SD: %u buffered",recorder.queued());
            dashboard.setRecordingStatus(sdStatus);
            recordingUI.update(recorder.queued(),recorder.saved(),recorder.dropped(),recorder.errors()+recordingSd.pruneErrors(),recordingSd.removed(),validEpoch(clock));
        }
        const bool plugAndPlay=usb.UpdatePlugAndPlay();
        touch.poll(plugAndPlay,millis(timer));
        keyboardInput.poll(plugAndPlay,setup.opened()&&!touch.opened(),millis(timer));
        setup.setKeyboardPresent(keyboardInput.connected());
        // Drain before processing pointer clicks that could change the active
        // field, so queued password characters do not land in another field.
        uint8_t key=0;
        for(unsigned i=0;i<128&&keyboardInput.pop(key);++i)setup.typeKey(key);
        key=0;
        gui.Update(plugAndPlay);
        keyboardInput.poll(false,setup.opened()&&!touch.opened(),millis(timer));
        // One bounded SD write or maintenance step, then yield and service UI.
        if(mounted&&!recorder.step(recordingSd,millis(timer))) {
            if(webStorage.step()){} // bounded read, only after pending recorder writes
            else if(!rebootPending&&!webStorage.downloading&&recordingSettings.mode!=RecordMode::Off)
                recordingSd.pruneStep(millis(timer),clock,recordingSettings.days);
            else if(!webStorage.downloading)recordingSd.pruneStep(millis(timer),0,0); // release maintenance handles
        }
        if(rebootPending) {
            if(!recorder.queued()) {
                setup.message("Recordings flushed. Restarting...");
                gui.Update(usb.UpdatePlugAndPlay());scheduler.MsSleep(300);reboot();
            }else if(uint32_t(millis(timer)-rebootStart)>=5000) {
                rebootPending=false;
                setup.message("Settings saved but SD flush failed. Restart cancelled; check Logging, then retry.");
            }
        }
        scheduler.MsSleep(5);
    }
}
} // namespace pcstats_pi
