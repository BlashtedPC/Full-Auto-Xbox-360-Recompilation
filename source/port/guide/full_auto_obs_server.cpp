#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include "full_auto_obs_server.h"
#include <charconv>
#include <thread>
#include <utility>

namespace full_auto::streamer_obs {
namespace {
#if defined(_WIN32)
using Socket=SOCKET;
constexpr auto kBad=INVALID_SOCKET;
void Close(Socket s) {closesocket(s);}
#else
using Socket=int;
constexpr auto kBad=-1;
void Close(Socket s) {close(s);}
#endif
struct ScopedSocket {
    Socket value{kBad};
    ~ScopedSocket(){if(value!=kBad) Close(value);}
};
constexpr std::string_view kPage = R"(<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="stylesheet" href="/overlay.css"><script defer src="/overlay.js"></script>
<title>Full Auto Stream Overlay</title></head><body>
<div id="status" hidden><strong>Full Auto</strong><span id="activity"></span></div>
</body></html>)";
constexpr std::string_view kCss=R"(html,body{margin:0;background:transparent;font:20px system-ui,sans-serif;color:#fff}
#status{width:max-content;max-width:90vw;background:#161b22ed;padding:12px 18px;border-radius:9px}
#status[hidden]{display:none}#activity{padding-left:12px;color:#e6bf84})";
constexpr std::string_view kJS=R"("use strict";
const status=document.getElementById("status"), activity=document.getElementById("activity");
async function tick(){
 const cancel=new AbortController();
 const timer=setTimeout(()=>cancel.abort(),750);
 try{
  const reply=await fetch("/state.json",{cache:"no-store",signal:cancel.signal});
  if(!reply.ok)throw Error();
  const data=await reply.json();
  if(!data||data.schema!==1)throw Error();
  const label=data.activity==="race"?"Race in progress":data.activity==="menu"?"Main menu":"";
  activity.textContent=label;
  status.hidden=!label;
 }catch(_){activity.textContent="";status.hidden=true;}
 finally{clearTimeout(timer);}
 setTimeout(tick,350);
}
tick();)";
bool WaitReadable(Socket s,std::chrono::milliseconds wait) {
#if !defined(_WIN32)
    if(s>=FD_SETSIZE) return false;
#endif
    fd_set set;FD_ZERO(&set);FD_SET(s,&set);
    timeval tv{static_cast<long>(wait.count()/1000),static_cast<long>(wait.count()%1000*1000)};
#if defined(_WIN32)
    return select(0,&set,nullptr,nullptr,&tv)==1;
#else
    return select(s+1,&set,nullptr,nullptr,&tv)==1;
#endif
}
void Deadline(Socket s) {
#if defined(_WIN32)
    DWORD limit=150;
#else
    timeval limit{0,150000};
#endif
    setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<const char*>(&limit),sizeof(limit));
}
void Send(Socket s,std::string_view msg) {
    while(!msg.empty()) {
#if defined(_WIN32)
        const int n=send(s,msg.data(),static_cast<int>(msg.size()),0);
#else
        const int n=static_cast<int>(send(s,msg.data(),msg.size(),MSG_NOSIGNAL));
#endif
        if(n<=0) break;
        msg.remove_prefix(static_cast<size_t>(n));
    }
}
constexpr char Lower(char c) {return c>='A'&&c<='Z'?char(c-'A'+'a'):c;}
constexpr bool EqualName(std::string_view a,std::string_view b) {
    if(a.size()!=b.size())return false;
    for(size_t i=0;i<a.size();++i)if(Lower(a[i])!=Lower(b[i]))return false;
    return true;
}
constexpr bool ValidName(std::string_view s) {
    if(s.empty())return false;
    for(char c:s)if(!((c>='0'&&c<='9')||(Lower(c)>='a'&&Lower(c)<='z')||c=='-'||c=='_'))return false;
    return true;
}
bool HostOkay(std::string_view request) {
    auto end=request.find("\r\n");
    if(end==request.npos) return false;
    request.remove_prefix(end+2);
    bool host=false,origin=false,site=false,length=false;
    while(!request.empty()) {
        end=request.find("\r\n");
        if(end==request.npos) return false;
        if(!end) break;
        const auto line=request.substr(0,end);
        request.remove_prefix(end+2);
        const auto colon=line.find(':');
        if(colon==line.npos || !ValidName(line.substr(0,colon)))return false;
        const auto key=line.substr(0,colon);
        auto val=line.substr(colon+1);
        while(!val.empty() && (val.front()==' '||val.front()=='\t'))val.remove_prefix(1);
        while(!val.empty() && (val.back()==' '||val.back()=='\t'))val.remove_suffix(1);
        for(unsigned char c:val)if((c<32&&c!='\t')||c==127)return false;
        if(EqualName(key,"Host")) {
            if(host || val!="127.0.0.1:19463")return false;
            host=true;
        } else if(EqualName(key,"Origin")) {
            if(origin || val!="http://127.0.0.1:19463")return false;
            origin=true;
        } else if(EqualName(key,"Sec-Fetch-Site")) {
            if(site || (val!="none" && val!="same-origin"))return false;
            site=true;
        } else if(EqualName(key,"Transfer-Encoding")) {
            return false;
        } else if(EqualName(key,"Content-Length")) {
            if(length || val!="0")return false;
            length=true;
        }
    }
    return host;
}
void Serve(Socket s,const State& state) {
    std::string request;
    char chunk[1024];
    const auto deadline=Clock::now()+std::chrono::milliseconds(150);
    while(request.size()<4096) {
        const auto remaining=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-Clock::now());
        if(remaining.count()<=0 || !WaitReadable(s,remaining)) return;
        const int n=static_cast<int>(recv(s,chunk,sizeof(chunk),0));
        if(n<=0) return;
        request.append(chunk,static_cast<size_t>(n));
        if(request.find("\r\n\r\n")!=request.npos) break;
    }
    Deadline(s);
    std::string_view body,type="text/plain; charset=utf-8",status="404 Not Found";
    std::string json;
    const auto header_end=request.find("\r\n\r\n");
    const auto line=std::string_view(request).substr(0,request.find("\r\n"));
    if(header_end==request.npos || request.size()>4096 || header_end+4!=request.size() || !HostOkay(std::string_view(request).substr(0,header_end+4))) {
        status="400 Bad Request";
    } else if(state.Enabled() && line.starts_with("GET ") && line.ends_with(" HTTP/1.1") && line.size()>13) {
        const auto path=line.substr(4,line.size()-4-9);
        if(path=="/") {body=kPage;type="text/html; charset=utf-8";status="200 OK";}
        else if(path=="/overlay.css") {body=kCss;type="text/css; charset=utf-8";status="200 OK";}
        else if(path=="/overlay.js") {body=kJS;type="text/javascript; charset=utf-8";status="200 OK";}
        else if(path=="/state.json") {json=state.Json();body=json;type="application/json";status="200 OK";}
    }
    std::string message="HTTP/1.1 ";
    message+=status;message+="\r\nConnection: close\r\nCache-Control: no-store\r\n"
       "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\n"
       "Content-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self'; "
       "connect-src 'self'; frame-ancestors 'none'; base-uri 'none'\r\nContent-Type: ";
    message+=type;message+="\r\nContent-Length: ";message+=std::to_string(body.size());
    message+="\r\n\r\n";message+=body;
    Send(s,message);
}
}
struct BrowserSource::Impl {
    State& state;
    std::jthread worker;
    std::atomic<bool> listening{};
    explicit Impl(State& s):state(s){}
};
BrowserSource::BrowserSource(State& state):impl_(std::make_unique<Impl>(state)){}
BrowserSource::~BrowserSource(){Stop();}
bool BrowserSource::Listening() const {return impl_->listening.load(std::memory_order_acquire);}
bool BrowserSource::Start() {
    if(!impl_->state.Enabled()) { Stop(); return false; }
    if(Listening()) return true;
    Stop();
    if(!impl_->state.Enabled()) return false;
#if defined(_WIN32)
    WSADATA config{};
    if(WSAStartup(MAKEWORD(2,2),&config)!=0) return false;
#endif
    Socket listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    const auto failure=[&](){
        if(listener!=kBad) Close(listener);
#if defined(_WIN32)
        WSACleanup();
#endif
        return false;
    };
    if(listener==kBad) return failure();
#if defined(_WIN32)
    BOOL exclusive=TRUE;
    if(setsockopt(listener,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&exclusive),
                  sizeof(exclusive))!=0) return failure();
#else
    const int reuse=1;
    if(setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof(reuse))!=0) return failure();
#endif
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_port=htons(kOverlayPort);
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(bind(listener,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))!=0 || listen(listener,4)!=0)
        return failure();
    impl_->listening.store(true,std::memory_order_release);
    try {
        impl_->worker=std::jthread([i=impl_.get(),listener](std::stop_token stop) {
            {
                const ScopedSocket server{listener};
                while(!stop.stop_requested() && i->state.Enabled()) {
                    if(!WaitReadable(listener,std::chrono::milliseconds(100))) continue;
                    const ScopedSocket client{accept(listener,nullptr,nullptr)};
                    if(client.value!=kBad) Serve(client.value,i->state);
                }
            }
            i->listening.store(false,std::memory_order_release);
#if defined(_WIN32)
            WSACleanup();
#endif
        });
    } catch(...) {
        impl_->listening.store(false,std::memory_order_release);
        return failure();
    }
    return true;
}
void BrowserSource::Stop() {
    if(impl_->worker.joinable()) {impl_->worker.request_stop();impl_->worker.join();}
}
}


