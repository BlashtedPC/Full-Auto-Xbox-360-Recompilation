#pragma once
#include "full_auto_wii_ir_sink.h"
#include "wii_ir_report.h"
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_properties.h>
#include <mutex>
#include <optional>

namespace full_auto::wii {
class SdlIrMailbox {
 public:
  SdlIrMailbox() = default;
  SdlIrMailbox(const SdlIrMailbox&)=delete;
  SdlIrMailbox& operator=(const SdlIrMailbox&)=delete;
  ~SdlIrMailbox(){Detach();}
  // Caller establishes physical type and allowed input role using the owned driver.
  // Attach/Detach are serialized on the input-owner thread, before SDL_CloseJoystick.
  bool Attach(SDL_Joystick* joystick,SensorRoute route,SDL_JoystickID expected) {
    if(properties_||!joystick||!expected||!route.device||!route.generation||
       SDL_GetJoystickID(joystick)!=expected)return false;
    const auto pid=SDL_GetJoystickProperties(joystick);
    if(!pid||!SDL_LockProperties(pid))return false;
    if(SDL_HasProperty(pid,FULL_AUTO_WII_IR_SINK_PROPERTY)){
      SDL_UnlockProperties(pid);return false;
    }
    {
      std::lock_guard hold(mu_);
      route_=route;id_=expected;last_=0;newest_.reset();
    }
    const bool ok=SDL_SetPointerProperty(pid,FULL_AUTO_WII_IR_SINK_PROPERTY,&sink_);
    SDL_UnlockProperties(pid);
    if(!ok){Clear();return false;}
    properties_=pid;
    return true;
  }
  void Detach(){
    if(!properties_)return;
    const auto p=properties_;
    properties_=0;
    // Stop further callbacks while the target is alive. Don't hold mu_ during SDL locking.
    if(SDL_LockProperties(p)){
      if(SDL_GetPointerProperty(p,FULL_AUTO_WII_IR_SINK_PROPERTY,nullptr)==&sink_)
        SDL_ClearProperty(p,FULL_AUTO_WII_IR_SINK_PROPERTY);
      SDL_UnlockProperties(p);
    }
    Clear();
  }
  std::optional<MotionIrReport> Take() {
    std::lock_guard hold(mu_);
    auto answer=newest_;
    newest_.reset();
    return answer;
  }
 private:
  void Clear(){
    std::lock_guard hold(mu_);
    route_={};id_=0;last_=0;newest_.reset();
  }
  static void SDLCALL OnReport(void* user,Uint32 id,Uint64 ns,const Uint8* body,unsigned size) {
    if(!user||!body||!ns||!id||(size!=18&&size!=22))return;
    auto& self=*static_cast<SdlIrMailbox*>(user);
    std::lock_guard hold(self.mu_);
    if(id!=self.id_||ns<=self.last_)return;
    const auto millis=ns/1000000u;
    auto read=ReadMotionIr(std::span(body,size),DeviceReportFraming::HidReportId,self.route_,millis);
    if(!read)return;
    self.last_=ns;
    self.newest_=*read;
  }
  FullAutoWiiIrSinkV1 sink_{FULL_AUTO_WII_IR_SINK_ABI,sizeof(FullAutoWiiIrSinkV1),this,OnReport};
  SDL_PropertiesID properties_{};
  std::mutex mu_;
  SensorRoute route_{};
  SDL_JoystickID id_{};
  Uint64 last_{};
  std::optional<MotionIrReport> newest_;
};
}

