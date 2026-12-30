#pragma once
// In-memory FatFs test double: no actual filesystem or hardware.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <algorithm>
using UINT=unsigned;
using FRESULT=int;
using FSIZE_t=size_t;
constexpr FRESULT FR_OK=0,FR_NO_FILE=1,FR_DISK_ERR=2,FR_EXIST=3;
constexpr unsigned FA_READ=1,FA_WRITE=2,FA_CREATE_ALWAYS=4,FA_OPEN_ALWAYS=8,AM_DIR=16;
struct FIL {std::string name;size_t pos=0;};
struct FATFS {};
struct DIR {std::vector<std::pair<std::string,unsigned>> entries;size_t pos=0;};
struct FILINFO {char fname[256]{};unsigned fattrib=0;};
inline std::map<std::string,std::vector<uint8_t>> fakeSdFiles;
inline std::set<std::string> fakeSdDirs;
inline bool fakeSdFailWrite=false,fakeSdFailSync=false,fakeSdFailRead=false;
inline FRESULT f_mount(FATFS*,const char*,int){return FR_OK;}
inline FRESULT f_open(FIL* f,const char* path,unsigned mode){
    f->name=path; f->pos=0;
    if(mode&FA_CREATE_ALWAYS)fakeSdFiles[path].clear();
    else if(mode&FA_OPEN_ALWAYS)fakeSdFiles[path];
    else if(!fakeSdFiles.count(path))return FR_NO_FILE;
    return FR_OK;
}
inline size_t f_size(FIL* f){return fakeSdFiles[f->name].size();}
inline FRESULT f_read(FIL* f,void* output,UINT n,UINT* got){
    if(fakeSdFailRead){*got=0;return FR_DISK_ERR;}
    auto& bytes=fakeSdFiles[f->name];*got=UINT(std::min<size_t>(n,bytes.size()-f->pos));
    if(*got)memcpy(output,bytes.data()+f->pos,*got);
    f->pos+=*got;return FR_OK;
}
inline FRESULT f_write(FIL* f,const void* input,UINT n,UINT* written){
    auto& bytes=fakeSdFiles[f->name];*written=fakeSdFailWrite?n/2:n;
    if(f->pos+*written>bytes.size())bytes.resize(f->pos+*written);
    memcpy(bytes.data()+f->pos,input,*written);f->pos+=*written;
    return fakeSdFailWrite?FR_DISK_ERR:FR_OK;
}
inline FRESULT f_lseek(FIL* f,FSIZE_t pos){if(pos>f_size(f))return FR_DISK_ERR;f->pos=pos;return FR_OK;}
inline FRESULT f_truncate(FIL* f){fakeSdFiles[f->name].resize(f->pos);return FR_OK;}
inline FRESULT f_sync(FIL*){return fakeSdFailSync?FR_DISK_ERR:FR_OK;}
inline FRESULT f_close(FIL*){return FR_OK;}
inline FRESULT f_unlink(const char* p){fakeSdFiles.erase(p);return FR_OK;}
inline FRESULT f_mkdir(const char* p){return fakeSdDirs.insert(p).second?FR_OK:FR_EXIST;}
inline FRESULT f_opendir(DIR* d,const char* path){
    if(!fakeSdDirs.count(path))return FR_NO_FILE;
    d->entries.clear();d->pos=0;const std::string prefix=std::string(path)+"/";
    auto add=[&](const std::string& name,unsigned attr){
        if(name.compare(0,prefix.size(),prefix))return;
        auto rest=name.substr(prefix.size());if(!rest.empty()&&rest.find('/')==std::string::npos)d->entries.emplace_back(rest,attr);
    };
    for(const auto& name:fakeSdDirs)add(name,AM_DIR);
    for(const auto& entry:fakeSdFiles)add(entry.first,0);
    return FR_OK;
}
inline FRESULT f_readdir(DIR* d,FILINFO* info){
    *info=FILINFO{};if(d->pos>=d->entries.size())return FR_OK;
    const auto& entry=d->entries[d->pos++];strncpy(info->fname,entry.first.c_str(),sizeof(info->fname)-1);info->fattrib=entry.second;return FR_OK;
}
inline FRESULT f_closedir(DIR*){return FR_OK;}
