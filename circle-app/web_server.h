#pragma once
#include <circle/sched/task.h>
#include <circle/sched/scheduler.h>
#include <circle/timer.h>
#include <circle/net/socket.h>
#include <circle/net/in.h>
#include "web_storage.h"
#include "web_page.h"
extern "C" int pbkdf2_sha1(const char*,const uint8_t*,size_t,int,uint8_t*,size_t);

namespace pcstats_pi {
// Single cooperative HTTP task. Never calls FatFs or LVGL. No dynamic request
// allocations, no TLS, no unauthenticated data, no writes or arbitrary paths.
class WebServer : public CTask {
    CNetSubSystem& net_;CScheduler& scheduler_;CTimer& timer_;
    const Model& model_;const Recorder& recorder_;const WebSettings& config_;
    const uint32_t& revision_;WebStorage& storage_;
    uint32_t session_=0,quickRevision_=0,quickTime_=0;
    bool quickReady_=false;uint8_t quick_[32]{};
    char header_[4097]{},received_[2048]{},json_[24576]{};
    uint32_t now(){return uint32_t(timer_.GetTicks())*10u;}
    bool authorized()const{return config_.enabled&&config_.configured&&session_==revision_;}
    bool send(CSocket& s,const void* data,unsigned n,bool protect=true){
        const char* p=static_cast<const char*>(data);uint32_t last=now();
        while(n){
            if(protect&&!authorized())return false;
            unsigned chunk=n>1024?1024:n;
            int wrote=s.Send(p,chunk,0);
            if(wrote<0||unsigned(wrote)>chunk)return false;
            if(wrote){n-=unsigned(wrote);p+=wrote;last=now();}
            if(uint32_t(now()-last)>3000)return false;
            scheduler_.MsSleep(wrote?1:10);
        }
        return true;
    }
    bool headers(CSocket& s,const char* status,const char* type,unsigned length,const char* extra="",bool protect=true){
        CString b;
        b.Format("HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nContent-Security-Policy: default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'\r\n%s\r\n",status,type,length,extra);
        return send(s,static_cast<const char*>(b),unsigned(strlen(b)),protect);
    }
    void reply(CSocket& s,const char* status,const char* type,const char* data,unsigned n,const char* extra="",bool protect=true){
        if(headers(s,status,type,n,extra,protect)&&n)send(s,data,n,protect);
    }
    void error(CSocket& s,const char* status,const char* text,bool protect=true,const char* extra=""){
        reply(s,status,"text/plain; charset=utf-8",text,unsigned(strlen(text)),extra,protect);
    }
    bool receive(CSocket& s,HttpRequest& r){
        unsigned n=0;header_[0]=0;uint32_t started=now();
        while(uint32_t(now()-started)<4000){
            int got=s.Receive(received_,sizeof(received_),MSG_DONTWAIT);
            if(got<0||unsigned(got)>sizeof(received_)||unsigned(got)>sizeof(header_)-1-n)return false;
            if(got){
                for(int i=0;i<got;++i)if(!received_[i])return false;
                memcpy(header_+n,received_,unsigned(got));n+=unsigned(got);header_[n]=0;
                char* end=findText(header_,"\r\n\r\n");if(end)return end+4==header_+n&&parseHttp(header_,r);
            }
            scheduler_.MsSleep(5);
        }
        return false;
    }
    bool login(const char* auth){
        char pass[64]{};uint8_t hash[32]{};
        if(quickRevision_!=revision_||uint32_t(now()-quickTime_)>60000){quickReady_=false;wipeSecret(quick_,sizeof(quick_));quickRevision_=revision_;}
        bool ok=basicPassword(auth,pass);
        // Verify against the persistent 4096-round hash once per settings
        // revision. Only an in-RAM derived verifier is cached;
        // recurring authenticated polling does not repeat expensive WPA KDF.
        if(ok&&quickReady_)ok=pbkdf2_sha1(pass,config_.salt,sizeof(config_.salt),16,hash,sizeof(hash))==0&&constantEqual(hash,quick_,sizeof(hash));
        else if(ok){
            ok=pbkdf2_sha1(pass,config_.salt,sizeof(config_.salt),4096,hash,sizeof(hash))==0&&constantEqual(hash,config_.digest,sizeof(hash));
            if(ok)quickReady_=pbkdf2_sha1(pass,config_.salt,sizeof(config_.salt),16,quick_,sizeof(quick_))==0;
        }
        if(ok)quickTime_=now();
        wipeSecret(pass,sizeof(pass));wipeSecret(hash,sizeof(hash));return ok;
    }
    bool waitStorage(WebStorage::Kind kind,const char* id="",unsigned day=0,unsigned off=0,unsigned len=0){
        uint32_t start=now();
        while(storage_.state!=WebStorage::Idle&&uint32_t(now()-start)<3000&&authorized())scheduler_.MsSleep(5);
        if(!authorized()||!storage_.start(kind,id,day,off,len))return false;
        while(storage_.state==WebStorage::Pending&&uint32_t(now()-start)<3000&&authorized())scheduler_.MsSleep(5);
        if(storage_.state==WebStorage::Done&&storage_.ok&&authorized())return true;
        storage_.cancel();return false;
    }
    void sendJson(CSocket& s,const WebJson& j){
        if(j.ok)reply(s,"200 OK","application/json",j.data,unsigned(j.len));else error(s,"500 Internal Server Error","Response too large");
    }
    void listing(CSocket& s,const char* path,bool machines){
        unsigned offset=0;char p[16],id[33]{};
        if(!param(path,"offset",p,sizeof(p))||!number(p,4096,offset)||(!machines&&(!param(path,"id",id,sizeof(id))||!webId(id)))){
            error(s,"400 Bad Request","Invalid listing");return;
        }
        if(!waitStorage(machines?WebStorage::Machines:WebStorage::Files,id,0,offset)){
            error(s,"404 Not Found","No recordings or SD busy");return;
        }
        WebJson j(json_,sizeof(json_));j.raw("{\"items\":[");
        for(unsigned i=0;i<storage_.count;++i){if(i)j.raw(",");if(machines)j.str(storage_.names[i]);else j.raw("%u",unsigned(storage_.days[i]));}
        j.raw("],\"more\":%s}",storage_.more?"true":"false");storage_.release();sendJson(s,j);
    }
    void download(CSocket& s,const char* path){
        char id[33],p[16];unsigned day=0;
        if(!param(path,"id",id,sizeof(id))||!webId(id)||!param(path,"day",p,sizeof(p))||!number(p,9999999,day)){
            error(s,"400 Bad Request","Invalid recording");return;
        }
        if(!waitStorage(WebStorage::Size,id,day)){error(s,"404 Not Found","Recording unavailable");return;}
        unsigned size=storage_.result;storage_.release();
        CString extra;
        if(day)extra.Format("Content-Disposition: attachment; filename=\"%s-D%07u.psr\"\r\n",id,day);
        else extra.Format("Content-Disposition: attachment; filename=\"%s-undated.psr\"\r\n",id);
        if(!headers(s,"200 OK","application/octet-stream",size,extra))return;
        const uint32_t start=now();
        for(unsigned offset=0;offset<size;){
            if(uint32_t(now()-start)>300000)return;
            unsigned len=size-offset;if(len>WebStorage::Chunk)len=WebStorage::Chunk;
            if(!waitStorage(WebStorage::Read,id,day,offset,len))return;
            bool ok=send(s,storage_.bytes,len);storage_.release();
            if(!ok)return;
            offset+=len;
        }
    }
    void handle(CSocket& s){
        if(s.SetOptionSendTimeout(3000000)<0)return;
        if(!config_.enabled||!config_.configured){error(s,"503 Service Unavailable","Web access disabled",false);return;}
        HttpRequest r;session_=revision_;bool parsed=receive(s,r);
        wipeSecret(header_,sizeof(header_));wipeSecret(received_,sizeof(received_));
        if(!parsed){wipeSecret(r.auth,sizeof(r.auth));error(s,"400 Bad Request","Invalid request");return;}
        bool valid=authorized()&&login(r.auth);wipeSecret(r.auth,sizeof(r.auth));
        if(!valid){error(s,"401 Unauthorized","Login required",false,"WWW-Authenticate: Basic realm=\"PC Stats Display Pi\"\r\n");scheduler_.MsSleep(250);return;}
        if(!strcmp(r.target,"/"))reply(s,"200 OK","text/html; charset=utf-8",WEB_PAGE,sizeof(WEB_PAGE)-1);
        else if(!strcmp(r.target,"/api/status")){
            // Cooperative tasks do not yield during snapshot creation.
            WebJson j(json_,sizeof(json_));webStatus(j,model_,now(),storage_.available(),recorder_.queued(),recorder_.saved(),recorder_.errors());sendJson(s,j);
        }else if(route(r.target,"/api/graph")){
            char id[33],m[16],range[16],unit[4];unsigned channel=0,span=0;
            if(!param(r.target,"id",id,sizeof(id))||!webId(id)||!param(r.target,"metric",m,sizeof(m))||!number(m,7,channel)||
               !param(r.target,"range",range,sizeof(range))||!number(range,5,span)||!param(r.target,"unit",unit,sizeof(unit))||(strcmp(unit,"c")&&strcmp(unit,"f"))){
                error(s,"400 Bad Request","Invalid graph query");return;
            }
            int index=model_.hosts().find(id);if(index<0){error(s,"404 Not Found","Unknown computer");return;}
            WebJson j(json_,sizeof(json_));webGraph(j,model_,unsigned(index),channel,span,now(),unit[0]=='f');sendJson(s,j);
        }else if(route(r.target,"/api/log-machines"))listing(s,r.target,true);
        else if(route(r.target,"/api/log-files"))listing(s,r.target,false);
        else if(route(r.target,"/api/download")){storage_.downloading=true;download(s,r.target);storage_.downloading=false;}
        else error(s,"404 Not Found","Not found");
    }
public:
    WebServer(CNetSubSystem& net,CScheduler& sched,CTimer& timer,const Model& model,const Recorder& rec,const WebSettings& config,const uint32_t& revision,WebStorage& storage)
        :CTask(32768),net_(net),scheduler_(sched),timer_(timer),model_(model),recorder_(rec),config_(config),revision_(revision),storage_(storage){}
    void Run() override {
        for(;;){
            if(!config_.enabled||!net_.IsRunning()){quickReady_=false;wipeSecret(quick_,sizeof(quick_));scheduler_.MsSleep(500);continue;}
            CSocket listener(&net_,IPPROTO_TCP);
            if(listener.Bind(80)<0||listener.Listen(2)<0){scheduler_.MsSleep(2000);continue;}
            while(net_.IsRunning()&&config_.enabled){
                CIPAddress ip;u16 port=0;CSocket* client=listener.Accept(&ip,&port);
                if(!client)break;
                handle(*client);delete client;scheduler_.MsSleep(5);
            }
            scheduler_.MsSleep(100);
        }
    }
};
}
