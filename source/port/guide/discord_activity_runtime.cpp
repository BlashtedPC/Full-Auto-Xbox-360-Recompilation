// Discord shows the game's own Xbox Live presence (rich_presence.h), over Discord's local pipe. No
// Discord library is needed; with Discord closed nothing happens.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <atomic>
#include <ctime>
#include <string>
#include <thread>
#include <vector>
#include "discord_activity_runtime.h"
#include "rich_presence.h"
namespace full_auto::streamer_obs {bool VerifiedDiscordSoloRace(const void*) noexcept;}
namespace full_auto::discord_presence {
bool HasVerifiedSoloRace(const void* runtime) noexcept{return full_auto::streamer_obs::VerifiedDiscordSoloRace(runtime);}
bool HasDynamicRuntime() noexcept{return true;}
namespace {
constexpr char kApplicationId[]="1584398394133053633";

class Pipe {
 public:
  ~Pipe(){Close();}
  bool Open() noexcept {
    for(int i=0;i<10;++i){
      const std::string name="\\\\.\\pipe\\discord-ipc-"+std::to_string(i);
      handle_=CreateFileA(name.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr);
      if(handle_!=INVALID_HANDLE_VALUE)return Send(0,std::string("{\"v\":1,\"client_id\":\"")+kApplicationId+"\"}");
    }
    return false;
  }
  bool Send(unsigned op,const std::string& json) noexcept {
    const unsigned head[2]={op,unsigned(json.size())};
    std::vector<char> frame(reinterpret_cast<const char*>(head),reinterpret_cast<const char*>(head)+sizeof head);
    frame.insert(frame.end(),json.begin(),json.end());
    DWORD done=0;
    if(handle_==INVALID_HANDLE_VALUE||!WriteFile(handle_,frame.data(),DWORD(frame.size()),&done,nullptr)||done!=frame.size()){Close();return false;}
    return true;
  }
  void Drain() noexcept {  // Discord answers every message; the answers are not needed
    DWORD waiting=0,read=0;char buffer[1024];
    while(handle_!=INVALID_HANDLE_VALUE&&PeekNamedPipe(handle_,nullptr,0,nullptr,&waiting,nullptr)&&waiting&&
          ReadFile(handle_,buffer,sizeof buffer,&read,nullptr)&&read){}
  }
  void Close() noexcept {if(handle_!=INVALID_HANDLE_VALUE)CloseHandle(handle_);handle_=INVALID_HANDLE_VALUE;}
  bool open() const noexcept{return handle_!=INVALID_HANDLE_VALUE;}
 private:
  HANDLE handle_{INVALID_HANDLE_VALUE};
};

std::string Field(const char* key,const std::string& value){
  return value.size()<2?std::string():std::string("\"")+key+"\":\""+value+"\",";
}
}  // namespace

struct DynamicPresence::Impl{
  std::atomic<bool> enabled{false},stop{false};
  std::thread worker;
  void Run() noexcept try {
    Pipe pipe;std::string sent;const auto started=std::time(nullptr);ULONGLONG next=0;unsigned nonce=0;
    while(!stop){
      Sleep(200);
      if(!enabled){pipe.Close();sent.clear();continue;}  // closing the pipe clears the status
      pipe.Drain();
      if(GetTickCount64()<next)continue;
      if(!pipe.open()){sent.clear();if(!pipe.Open()){next=GetTickCount64()+15000;continue;}next=GetTickCount64()+1000;continue;}
      const auto lines=rich::Lines();
      const std::string activity=Field("details",lines.first)+Field("state",lines.second)+
          "\"timestamps\":{\"start\":"+std::to_string(started)+"}";
      if(activity==sent)continue;
      if(pipe.Send(1,"{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":"+std::to_string(GetCurrentProcessId())+
                     ",\"activity\":{"+activity+"}},\"nonce\":\""+std::to_string(++nonce)+"\"}")){
        sent=activity;next=GetTickCount64()+4000;  // Discord takes five updates in twenty seconds
      }
    }
  } catch(...) {}
};
DynamicPresence::DynamicPresence():impl_(std::make_unique<Impl>()){}
DynamicPresence::~DynamicPresence(){
  if(!impl_)return;
  impl_->stop=true;
  if(impl_->worker.joinable())impl_->worker.join();
}
void DynamicPresence::Update(bool enabled,fa_discord_activity_v2) noexcept try {
  if(!impl_)return;
  impl_->enabled=enabled;
  if(enabled&&!impl_->worker.joinable())impl_->worker=std::thread([impl=impl_.get()]{impl->Run();});
}catch(...){}
}
