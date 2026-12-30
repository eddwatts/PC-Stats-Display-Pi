#pragma once
#include "sd_recording.h"
#include "core/pi_web.h"

namespace pcstats_pi {
// Cooperative mailbox: only the display task calls FatFs. Web task never
// owns an open FIL or DIR, including while TCP is stalled.
class WebStorage {
public:
    enum Kind { Machines, Files, Size, Read };
    enum State { Idle, Pending, Done };
    static constexpr unsigned Page=20,Chunk=3200;
    State state=Idle;Kind kind=Machines;
    bool downloading=false;
    char id[33]{},names[Page][33]{};
    uint32_t days[Page]{},day=0,offset=0,length=0,result=0;
    unsigned count=0;bool ok=false,more=false;
    uint8_t bytes[Chunk]{};
private:
    bool mounted_,opened_=false,cancelled_=false;
    DIR dir_{};unsigned skipped_=0;
    void finish(bool success) {
        if(opened_){if(f_closedir(&dir_)!=FR_OK)success=false;opened_=false;}
        ok=success;state=cancelled_?Idle:Done;
    }
    static bool validDay(uint32_t d){return !d||(d>=utcDay(kMinEpoch)&&d<=utcDay(kMaxEpoch));}
public:
    explicit WebStorage(bool mounted):mounted_(mounted){}
    bool available()const{return mounted_;}
    bool start(Kind k,const char* machine="",uint32_t d=0,uint32_t off=0,uint32_t len=0){
        if(state!=Idle||!mounted_||(k!=Machines&&!webId(machine))||!validDay(d))return false;
        if((k==Machines||k==Files)&&off>4096)return false;
        if(k==Read&&(!len||len>Chunk||len%sizeof(RecordRow)||off%sizeof(RecordRow)||off>kFileLimit||len>kFileLimit-off))return false;
        kind=k;if(k==Machines)id[0]=0;else memcpy(id,machine,33);day=d;offset=off;length=len;result=0;count=skipped_=0;more=ok=cancelled_=false;state=Pending;return true;
    }
    void release(){if(state==Done)state=Idle;}
    void cancel(){if(state==Pending)cancelled_=true;else release();}
    bool step(){
        if(state!=Pending)return false;
        if(cancelled_){finish(false);return true;}
        CString path;
        if(kind==Machines||kind==Files){
            if(!opened_){
                if(kind==Machines)path.Format("%s",kLogRoot);else path.Format("%s/%s",kLogRoot,id);
                if(f_opendir(&dir_,path)!=FR_OK){finish(false);return true;}
                opened_=true;
            }
            for(unsigned i=0;i<4;++i){
                FILINFO f{};auto r=f_readdir(&dir_,&f);
                if(r!=FR_OK||!f.fname[0]){finish(r==FR_OK);break;}
                uint32_t d=0;
                bool good=kind==Machines?(f.fattrib&AM_DIR)&&webId(f.fname):
                    !(f.fattrib&AM_DIR)&&(parseDayName(f.fname,d)||!strcmp(f.fname,"undated.psr")||!strcmp(f.fname,"UNDATED.PSR"));
                if(!good)continue;
                if(skipped_<offset){++skipped_;continue;}
                if(count==Page){more=true;finish(true);break;}
                if(kind==Machines)memcpy(names[count],f.fname,33);else days[count]=d;
                ++count;
            }
            return true;
        }
        if(day)path.Format("%s/%s/D%07u.psr",kLogRoot,id,day);
        else path.Format("%s/%s/undated.psr",kLogRoot,id);
        FIL file;
        if(f_open(&file,path,FA_READ)!=FR_OK){finish(false);return true;}
        FSIZE_t size=f_size(&file);
        bool success=size>=sizeof(RecordRow)&&size<=kFileLimit;
        if(success&&kind==Size){
            RecordRow row;UINT got=0;
            success=f_read(&file,&row,sizeof(row),&got)==FR_OK&&got==sizeof(row)&&validRow(row)&&rowDay(row)==day;
            if(success)result=uint32_t(size-size%sizeof(row));
        }else if(success&&kind==Read){
            UINT got=0;success=offset<=size&&length<=size-offset&&f_lseek(&file,offset)==FR_OK&&f_read(&file,bytes,length,&got)==FR_OK&&got==length;
            if(success)result=got;
        }
        if(f_close(&file)!=FR_OK)success=false;
        finish(success);return true;
    }
};
}
