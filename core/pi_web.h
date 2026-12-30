#pragma once
#include "pi_settings.h"
#include "pi_model.h"
#include "pi_graph.h"
#include "pi_colors.h"
#include <stdarg.h>

namespace pcstats_pi {
// Tiny bounded JSON writer for the freestanding Circle target. It avoids
// newlib printf/locale dependencies and escapes every externally supplied value.
class WebJson {
public:
    char* data;size_t cap,len=0;bool ok=true;
    WebJson(char* p,size_t n):data(p),cap(n){if(cap)data[0]=0;else ok=false;}
    void ch(char c){if(!ok)return;if(len+1>=cap){ok=false;return;}data[len++]=c;data[len]=0;}
    void text(const char* s){while(*s&&ok)ch(*s++);}
    void uint(unsigned v){char b[11];unsigned n=0;do{b[n++]=char('0'+v%10);v/=10;}while(v);while(n)ch(b[--n]);}
    void sint(int v){if(v<0){ch('-');uint(0u-unsigned(v));}else uint(unsigned(v));}
    void raw(const char* fmt,...){
        va_list args;va_start(args,fmt);
        for(;*fmt&&ok;++fmt){
            if(*fmt!='%'){ch(*fmt);continue;}
            switch(*++fmt){case 's':text(va_arg(args,const char*));break;case 'u':uint(va_arg(args,unsigned));break;
            case 'd':sint(va_arg(args,int));break;default:ok=false;break;}
        }
        va_end(args);
    }
    void str(const char* p){
        ch('"');for(;*p&&ok;++p){unsigned c=uint8_t(*p);if(c=='"'||c==92){ch(92);ch(char(c));}
        else if(c<32||c>126){text("\\u00");ch(hexDigit(c>>4));ch(hexDigit(c));}else ch(char(c));}ch('"');
    }
    void value(bool valid,uint16_t v){if(!valid){text("null");return;}uint(v/10);ch('.');uint(v%10);}
};
inline char* findText(char* p,const char* needle){size_t n=strlen(needle);for(;*p;++p)if(!strncmp(p,needle,n))return p;return nullptr;}

struct WebSettings {
    bool enabled=false,configured=false;
    uint8_t salt[16]{},digest[32]{};
};
constexpr unsigned kWebSettingsBytes=62;
inline void encodeWeb(const WebSettings& s,uint32_t gen,uint8_t (&p)[kWebSettingsBytes]) {
    memset(p,0,sizeof(p));memcpy(p,"PWS5",4);write32(p+4,gen);
    p[8]=s.enabled;p[9]=s.configured;memcpy(p+10,s.salt,16);memcpy(p+26,s.digest,32);
    write32(p+58,crc(p,58));
}
inline bool decodeWeb(const uint8_t (&p)[kWebSettingsBytes],WebSettings& s,uint32_t& gen) {
    if(memcmp(p,"PWS5",4)||read32(p+58)!=crc(p,58)||p[8]>1||p[9]>1||(p[8]&&!p[9]))return false;
    s.enabled=p[8];s.configured=p[9];memcpy(s.salt,p+10,16);memcpy(s.digest,p+26,32);gen=read32(p+4);return true;
}
inline void wipeSecret(void* ptr,size_t n) {volatile uint8_t* p=static_cast<volatile uint8_t*>(ptr);while(n--)*p++=0;}
inline bool constantEqual(const uint8_t* a,const uint8_t* b,size_t n) {
    unsigned diff=0;while(n--)diff|=*a++^*b++;return diff==0;
}
inline bool lowerEqual(const char* a,const char* b,size_t n) {
    for(size_t i=0;i<n;++i)if(lowerAscii(a[i])!=lowerAscii(b[i]))return false;
    return true;
}
inline int base64Value(char c) {
    if(c>='A'&&c<='Z')return c-'A';
    if(c>='a'&&c<='z')return c-'a'+26;
    if(c>='0'&&c<='9')return c-'0'+52;
    return c=='+'?62:c=='/'?63:-1;
}
inline bool basicPassword(const char* value,char (&pass)[64]) {
    if(strlen(value)<6||!lowerEqual(value,"Basic ",6))return false;
    const char* p=value+6;size_t len=strlen(p);
    if(!len||len>96||len%4)return false;
    char decoded[73]{};size_t n=0;bool ok=true;
    for(size_t i=0;i<len;i+=4) {
        int a=base64Value(p[i]),b=base64Value(p[i+1]),c=base64Value(p[i+2]),d=base64Value(p[i+3]);
        bool padC=p[i+2]=='=',padD=p[i+3]=='=';
        if(a<0||b<0||(!padC&&c<0)||(!padD&&d<0)||(padC&&!padD)||((padC||padD)&&i+4!=len)||
           (padC&&(b&15))||(!padC&&padD&&(c&3))){ok=false;break;}
        decoded[n++]=char((a<<2)|(b>>4));
        if(!padC)decoded[n++]=char((b<<4)|(c>>2));
        if(!padD)decoded[n++]=char((c<<6)|d);
    }
    if(ok&&n>=14&&n<=69&&!memcmp(decoded,"admin:",6)&&strlen(decoded)==n&&printable(decoded+6,8,63))
        memcpy(pass,decoded+6,n-5);
    else ok=false;
    wipeSecret(decoded,sizeof(decoded));return ok;
}
struct HttpRequest {char target[192]{},auth[110]{};};
// One complete header, no body, no pipelining. Mutates receive buffer.
inline bool parseHttp(char* p,HttpRequest& out) {
    out=HttpRequest{};
    if(strncmp(p,"GET ",4))return false;
    char* e=findText(p,"\r\n");if(!e)return false;*e=0;
    char* space=strchr(p+4,' ');if(!space)return false;*space++=0;
    if(strcmp(space,"HTTP/1.1")&&strcmp(space,"HTTP/1.0"))return false;
    size_t n=strlen(p+4);if(n<1||n>=sizeof(out.target)||p[4]!='/')return false;
    for(size_t i=0;i<n;++i)if(p[4+i]<33||p[4+i]>126)return false;
    memcpy(out.target,p+4,n+1);p=e+2;
    bool auth=false;
    for(;;) {
        e=findText(p,"\r\n");if(!e)return false;*e=0;
        if(!*p)return true;
        char* colon=strchr(p,':');if(!colon||p==colon)return false;
        size_t len=colon-p;for(char* q=p;q<colon;++q)if(*q<=32||*q>=127)return false;
        char* v=colon+1;while(*v==' '||*v=='\t')++v;
        if(len==13&&lowerEqual(p,"Authorization",13)){
            if(auth||strlen(v)>=sizeof(out.auth))return false;
            auth=true;memcpy(out.auth,v,strlen(v)+1);
        }
        if(len==17&&lowerEqual(p,"Transfer-Encoding",17))return false;
        if(len==14&&lowerEqual(p,"Content-Length",14)&&strcmp(v,"0"))return false;
        p=e+2;
    }
}
inline bool webId(const char* id){return strlen(id)==32&&pcstats_net::hexId(id,32);}
inline bool number(const char* s,unsigned max,unsigned& n) {
    if(!*s)return false;
    n=0;for(;*s;++s){if(*s<'0'||*s>'9')return false;unsigned d=*s-'0';if(d>max||n>(max-d)/10)return false;n=n*10+d;}return true;
}
inline bool param(const char* target,const char* name,char* out,size_t cap) {
    const char* p=strchr(target,'?');if(!p)return false;
    size_t len=strlen(name);bool found=false;
    while(*++p) {
        const char* e=strchr(p,'&');if(!e)e=p+strlen(p);
        if(size_t(e-p)>len&&!memcmp(p,name,len)&&p[len]=='=') {
            size_t n=e-p-len-1;if(found||!n||n>=cap)return false;
            memcpy(out,p+len+1,n);out[n]=0;found=true;
        }
        p=e;if(!*p)break;
    }
    return found;
}
inline bool route(const char* target,const char* path) {
    size_t n=strlen(path);return !strncmp(target,path,n)&&(target[n]==0||target[n]=='?');
}
inline void webStatus(WebJson& j,const Model& model,uint32_t now,bool sd,unsigned queued,unsigned saved,unsigned errors) {
    j.raw("{\"sd\":%s,\"queued\":%u,\"saved\":%u,\"errors\":%u,\"hosts\":[",sd?"true":"false",queued,saved,errors);
    for(unsigned i=0;i<model.hosts().count();++i) {
        const auto& h=model.hosts().at(i);const auto& f=h.frame;bool live=h.live(now);
        if(i)j.raw(",");
        j.raw("{\"id\":");j.str(f.id);j.raw(",\"name\":");j.str(f.name);
        j.raw(",\"cpu\":");j.str(f.cpu.name);j.raw(",\"gpu\":");j.str(f.gpu.name);
        j.raw(",\"live\":%s,\"values\":[",live?"true":"false");
        for(unsigned k=0;k<8;++k){if(k)j.raw(",");j.value(live&&(f.sample.valid&(1u<<k)),f.sample.values[k]);}
        j.raw("],\"colors\":[");
        for(unsigned k=0;k<8;++k){if(k)j.raw(",");j.raw("%u",unsigned(metricColor(k,f.cpu,f.gpu)));}
        j.raw("],\"faults\":%u,\"packets\":%u,\"gaps\":%u,\"down\":",live?unsigned(f.faults):0u,unsigned(h.packets),unsigned(h.gaps));
        if(live&&f.downValid)j.raw("%u",unsigned(f.down));else j.raw("null");
        j.raw(",\"up\":");if(live&&f.upValid)j.raw("%u",unsigned(f.up));else j.raw("null");j.raw("}");
    }
    j.raw("]}");
}
inline void webGraph(WebJson& j,const Model& model,unsigned host,unsigned metric,unsigned range,uint32_t now,bool fahrenheit) {
    int32_t points[GRAPH_POINTS];
    auto info=makeGraph(model.historyAt(host),metric,now,GRAPH_RANGES[range],
        fahrenheit?pcstats_units::TemperatureUnit::Fahrenheit:pcstats_units::TemperatureUnit::Celsius,points,GRAPH_POINTS);
    j.raw("{\"min\":%d,\"max\":%d,\"samples\":%u,\"points\":[",int(info.minimum),int(info.maximum),info.samples);
    for(unsigned i=0;i<GRAPH_POINTS;++i){if(i)j.raw(",");if(points[i]==NO_POINT)j.raw("null");else j.raw("%d",int(points[i]));}
    j.raw("]}");
}
}
