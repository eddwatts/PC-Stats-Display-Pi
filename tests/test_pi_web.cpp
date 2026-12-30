#include <cassert>
#include <cstdio>
#include <string>
#include "../circle-app/web_store.h"
#include "../circle-app/web_storage.h"
using namespace pcstats_pi;
int main(){
    HttpRequest r;
    char request[]="GET /api/status HTTP/1.1\r\nHost: pi\r\nAuthorization: Basic YWRtaW46cGFzc3dvcmQ=\r\n\r\n";
    assert(parseHttp(request,r)&&!strcmp(r.target,"/api/status"));
    char pass[64]{};assert(basicPassword(r.auth,pass)&&!strcmp(pass,"password"));
    assert(!basicPassword("Basic YWRtaW46cGFzc3dvcmQ==",pass));
    assert(!basicPassword("Basic YWRtaW46AA==",pass));
    char invalid[]="POST /api/status HTTP/1.1\r\n\r\n";assert(!parseHttp(invalid,r));
    char dup[]="GET / HTTP/1.1\r\nAuthorization: Basic 1\r\nauthorization: Basic 2\r\n\r\n";assert(!parseHttp(dup,r));
    char body[]="GET / HTTP/1.1\r\nContent-Length: 5\r\n\r\n";assert(!parseHttp(body,r));
    char p[33];assert(param("/api/graph?id=11111111111111111111111111111111&range=3","id",p,sizeof(p))&&webId(p));
    assert(!param("/x?id=a&id=b","id",p,sizeof(p)));
    assert(!webId("../pcstats0.cfg"));
    unsigned n;assert(number("7",7,n)&&n==7&&!number("8",7,n)&&!number("99999999999999",7,n));
    WebSettings ws,ws2;ws.enabled=ws.configured=true;ws.salt[0]=11;ws.digest[0]=99;
    WebStore store(true);assert(store.save(ws));
    ws.enabled=false;fakeSdFailWrite=true;assert(!store.save(ws));fakeSdFailWrite=false;
    WebStore reload(true);assert(reload.load(ws2)&&ws2.enabled&&ws2.digest[0]==99);
    assert(reload.save(ws));WebStore reopen(true);assert(reopen.load(ws2)&&!ws2.enabled&&ws2.configured);
    char json[1024];WebJson j(json,sizeof(json));j.str("test\"\\\n");assert(!strcmp(json,"\"test\\\"\\\\\\u000a\""));
    char tiny[3];WebJson j2(tiny,sizeof(tiny));j2.str("oversize");assert(!j2.ok);
    Model model(nullptr,0);WebJson j3(json,sizeof(json));webStatus(j3,model,0,true,2,3,4);
    assert(j3.ok&&!strcmp(json,"{\"sd\":true,\"queued\":2,\"saved\":3,\"errors\":4,\"hosts\":[]}"));
    const char* id="11111111111111111111111111111111";
    pcstats_net::Frame f;strcpy(f.id,id);strcpy(f.session,"0123456789abcdef");strcpy(f.name,"Bench_PC");f.utc=kMinEpoch;
    RecordRow rows[2]={makeRow(f,0,0,RowKind::Sample),makeRow(f,1000,0,RowKind::Sample)};
    SdRecording sd(true);auto day=utcDay(f.utc);assert(sd.append(id,day,rows,2)==2);
    WebStorage files(true);
    auto finish=[&](){for(unsigned i=0;i<100&&files.state==WebStorage::Pending;++i)files.step();assert(files.state==WebStorage::Done&&files.ok);};
    assert(files.start(WebStorage::Machines));finish();assert(files.count==1&&!strcmp(files.names[0],id));files.release();
    assert(files.start(WebStorage::Files,id));finish();assert(files.count==1&&files.days[0]==day);files.release();
    assert(files.start(WebStorage::Size,id,day));finish();assert(files.result==200);files.release();
    assert(files.start(WebStorage::Read,id,day,100,100));finish();assert(!memcmp(files.bytes,&rows[1],100));files.release();
    assert(!files.start(WebStorage::Read,"../",day,0,100));
    assert(!files.start(WebStorage::Read,id,day,0,3201));
    assert(files.start(WebStorage::Files,id));files.cancel();files.step();assert(files.state==WebStorage::Idle);
    std::puts("Pi web: HTTP/auth bounds, credentials persistence, escaped JSON, SD listing and bounded reads passed");
}
