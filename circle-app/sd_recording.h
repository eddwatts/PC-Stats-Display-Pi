#pragma once
#include <fatfs/ff.h>
#include <circle/string.h>
#include "core/pi_recording.h"

namespace pcstats_pi {
constexpr const char* kLogRoot="SD:/pcstats-log";
constexpr uint32_t kFileLimit=16u*1024u*1024u; // distinct cap for each machine/day, including undated
inline char lowerAsciiLog(char c){return c>='A'&&c<='Z'?char(c+32):c;}
inline bool parseDayName(const char* s,uint32_t& day) {
    if(strlen(s)!=12||(s[0]!='D'&&s[0]!='d')||s[8]!='.'||lowerAsciiLog(s[9])!='p'||lowerAsciiLog(s[10])!='s'||lowerAsciiLog(s[11])!='r')return false;
    uint32_t value=0;
    for(unsigned i=1;i<8;++i){if(s[i]<'0'||s[i]>'9')return false;value=value*10+uint32_t(s[i]-'0');}
    if(value<utcDay(kMinEpoch)||value>utcDay(kMaxEpoch))return false;
    day=value;return true;
}
class SdRecording : public RecordingSink {
    bool mounted_,rootReady_=false;
    bool rootOpen_=false,childOpen_=false,pruning_=false;
    DIR root_{},child_{};
    char childId_[33]{};
    uint32_t pruneDay_=0,pruneCutoff_=0,retryPrune_=0;
    uint8_t pruneDays_=0;
    uint32_t removed_=0,pruneErrors_=0;
    static bool mkdir(const char* path){const auto r=f_mkdir(path);return r==FR_OK||r==FR_EXIST;}
    bool ensureRoot(){
        if(!mounted_)return false;
        if(!rootReady_)rootReady_=mkdir(kLogRoot);
        return rootReady_;
    }
    static bool readRow(FIL& file,FSIZE_t offset,RecordRow& row) {
        UINT n=0;return f_lseek(&file,offset)==FR_OK&&f_read(&file,&row,sizeof(row),&n)==FR_OK&&n==sizeof(row)&&validRow(row);
    }
    static bool close(FIL& file,bool ok){return f_close(&file)==FR_OK&&ok;}
    static bool idValid(const char* id){return id&&strlen(id)==32&&pcstats_net::hexId(id,32);}
    static void pathFor(CString& path,const char* id,uint32_t day) {
        if(day)path.Format("%s/%s/D%07u.psr",kLogRoot,id,day);
        else path.Format("%s/%s/undated.psr",kLogRoot,id);
    }
    void finishPrune(){
        if(childOpen_)f_closedir(&child_);
        if(rootOpen_)f_closedir(&root_);
        childOpen_=rootOpen_=pruning_=false;
    }
public:
    explicit SdRecording(bool mounted):mounted_(mounted){}
    uint32_t removed()const{return removed_;}
    uint32_t pruneErrors()const{return pruneErrors_;}
    bool available()const{return mounted_;}
    unsigned append(const char* id,uint32_t day,const RecordRow* rows,unsigned count) override {
        if(!idValid(id)||!count||count>kWriteRows||!ensureRoot())return 0;
        for(unsigned i=0;i<count;++i)if(!validRow(rows[i])||rowDay(rows[i])!=day)return 0;
        CString dir,path;dir.Format("%s/%s",kLogRoot,id);
        if(!mkdir(dir))return 0;
        pathFor(path,id,day);
        FIL file;
        if(f_open(&file,path,FA_OPEN_ALWAYS|FA_READ|FA_WRITE)!=FR_OK)return 0;
        FSIZE_t length=f_size(&file);
        if(length>kFileLimit){close(file,false);return 0;}
        // Refuse to overwrite a foreign file. A tail can be repaired only in
        // a valid app-owned file or a first interrupted (sub-record) write.
        RecordRow check;
        if(length>=sizeof(RecordRow)&&(!readRow(file,0,check)||rowDay(check)!=day)){
            close(file,false);return 0;
        }
        FSIZE_t end=length-length%sizeof(RecordRow);
        RecordRow last;
        unsigned invalid=0;
        while(end){
            UINT got=0;
            if(f_lseek(&file,end-sizeof(RecordRow))!=FR_OK||
               f_read(&file,&last,sizeof(last),&got)!=FR_OK||got!=sizeof(last)){
                close(file,false);return 0;
            }
            if(validRow(last))break;
            end-=sizeof(RecordRow);
            if(++invalid>kWriteRows){close(file,false);return 0;}
        }
        if(end&&rowDay(last)!=day){close(file,false);return 0;}
        if(end!=length){
            if(f_lseek(&file,end)!=FR_OK||f_truncate(&file)!=FR_OK||f_sync(&file)!=FR_OK){close(file,false);return 0;}
        }
        // A sync/close failure can mean a complete prefix is already on disk.
        // Confirm its exact final record on retry to avoid duplicating rows.
        unsigned prefix=0;
        if(end)for(unsigned i=0;i<count;++i)if(sameRow(rows[i],last))prefix=i+1;
        if(prefix==count)return close(file,f_sync(&file)==FR_OK)?prefix:0;
        const unsigned room=unsigned((kFileLimit-end)/sizeof(RecordRow));
        unsigned n=count-prefix;if(n>room)n=room;
        if(!n)return close(file,f_sync(&file)==FR_OK)?prefix:0;
        if(f_lseek(&file,end)!=FR_OK){close(file,false);return 0;}
        UINT wrote=0;const UINT bytes=n*sizeof(RecordRow);
        const bool ok=f_write(&file,rows+prefix,bytes,&wrote)==FR_OK&&wrote==bytes&&f_sync(&file)==FR_OK;
        // On uncertainty retry; the bounded tail scan will repair a torn row.
        return close(file,ok)?prefix+n:0;
    }
    // Delete only dated, recognized application records strictly older than
    // the retention window. No clock => no deletion. Unknown-date files are
    // capped but never automatically deleted. Process one directory entry per
    // iteration so maintenance cannot monopolize the display or network.
    bool pruneStep(uint32_t now,uint64_t ntp,uint8_t days) {
        const uint32_t today=utcDay(ntp);
        if(!today||!days||!mounted_){if(pruning_)finishPrune();return false;}
        // Cancel an outdated pass if date or retention changed mid-scan.
        if(pruning_&&(today!=pruneDay_||days!=pruneDays_))finishPrune();
        if(!pruning_){
            if(pruneDay_==today&&pruneDays_==days&&uint32_t(now-retryPrune_)<3600000u)return false;
            pruneDay_=today;pruneDays_=days;retryPrune_=now;pruneCutoff_=today>=days?today-days+1:0;
            if(!ensureRoot()||f_opendir(&root_,kLogRoot)!=FR_OK){++pruneErrors_;return true;}
            rootOpen_=pruning_=true;return true;
        }
        FILINFO info{};
        if(childOpen_){
            const auto res=f_readdir(&child_,&info);
            if(res!=FR_OK||!info.fname[0]){if(res!=FR_OK)++pruneErrors_;f_closedir(&child_);childOpen_=false;return true;}
            uint32_t day;
            if(!(info.fattrib&AM_DIR)&&parseDayName(info.fname,day)&&day<pruneCutoff_){
                CString path;path.Format("%s/%s/%s",kLogRoot,childId_,info.fname);
                // Verify the format before unlinking: do not delete arbitrary
                // files placed in this namespace with a matching suffix.
                FIL file;RecordRow row;
                if(f_open(&file,path,FA_READ)==FR_OK){
                    const bool ours=readRow(file,0,row)&&rowDay(row)==day;
                    if(close(file,ours)){
                        if(f_unlink(path)==FR_OK)++removed_;else ++pruneErrors_;
                    }
                }
            }
            return true;
        }
        const auto res=f_readdir(&root_,&info);
        if(res!=FR_OK||!info.fname[0]){if(res!=FR_OK)++pruneErrors_;finishPrune();return true;}
        if((info.fattrib&AM_DIR)&&idValid(info.fname)){
            memcpy(childId_,info.fname,33);CString path;path.Format("%s/%s",kLogRoot,childId_);
            if(f_opendir(&child_,path)==FR_OK)childOpen_=true;else ++pruneErrors_;
        }
        return true;
    }
};
}
