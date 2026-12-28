#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <cstdint>
#include <limits>
#include <mutex>
#include "steam_controller_identity.h"
#include "steam_trackpad_mouse.h"

namespace recomp::steam_pad {
struct CapturedSdl {
  SDL_JoystickID id{};
  Uint64 stamp{};
  Kind kind{};
  Pad pad{};
  unsigned finger{};
  float x{},y{};
  static CapturedSdl Parse(const SDL_Event& e) noexcept {
    switch(e.type) {
      case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
      case SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION:
      case SDL_EVENT_GAMEPAD_TOUCHPAD_UP:
        if(e.gtouchpad.touchpad<0||e.gtouchpad.touchpad>1||e.gtouchpad.finger!=0)return {};
        return {e.gtouchpad.which,e.gtouchpad.timestamp,
                e.type==SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN?Kind::touch_down:
                e.type==SDL_EVENT_GAMEPAD_TOUCHPAD_UP?Kind::touch_up:Kind::motion,
                static_cast<Pad>(e.gtouchpad.touchpad),0,e.gtouchpad.x,e.gtouchpad.y};
      case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
      case SDL_EVENT_JOYSTICK_BUTTON_UP:
        // SDL 3.4.14 HIDAPI Triton raw buttons: 16 right, 17 left. Never parse the
        // mapped GAMEPAD_BUTTON counterparts or Steam Input emulated clicks.
        if(e.jbutton.button!=16 && e.jbutton.button!=17)return {};
        return {e.jbutton.which,e.jbutton.timestamp,
                e.type==SDL_EVENT_JOYSTICK_BUTTON_DOWN?Kind::click_down:Kind::click_up,
                e.jbutton.button==16?Pad::right:Pad::left,0,0,0};
      default:return {};
    }
  }
};
class SdlTrackpad {
 public:
  SdlTrackpad()=default;
  SdlTrackpad(const SdlTrackpad&)=delete;
  SdlTrackpad& operator=(const SdlTrackpad&)=delete;
  ~SdlTrackpad(){if(watching_)SDL_RemoveEventWatch(&Watch,this);}
  template<class Sink>
  void Pump(SDL_JoystickID id,std::uint64_t title,std::uint64_t view,Pad pad,
            bool foreground,bool want_native,bool accepts,Sink&& sink) {
    if(!watching_&&want_native) watching_=SDL_AddEventWatch(&Watch,this);
    if(!watching_)return;
    bool confirmed=false, neutral=false;
    if(want_native && accepts && foreground && id && title && view) {
      SDL_LockJoysticks();
      if (auto* gp=SDL_GetGamepadFromID(id);gp && SDL_GamepadConnected(gp) &&
          !SDL_IsJoystickVirtual(id) && !SDL_GetGamepadSteamHandle(gp) &&
          Identify(SDL_GetGamepadVendor(gp),SDL_GetGamepadProduct(gp))==Family::triton &&
          SDL_GetNumGamepadTouchpads(gp)==2 &&
          SDL_GetNumGamepadTouchpadFingers(gp,static_cast<int>(pad))==1) {
        if (auto* js=SDL_GetGamepadJoystick(gp);js &&
            SDL_GetJoystickGUID(js).data[14]=='h' && SDL_GetNumJoystickButtons(js)>17) {
          confirmed=true;
          neutral=!SDL_GetJoystickButton(js,pad==Pad::right?16:17);
        }
      }
      SDL_UnlockJoysticks();
    }
    std::array<CapturedSdl,96> pending;
    std::size_t n=0;
    bool overflow=false;
    const auto now=SDL_GetTicksNS();
    const Owner owner{view,title,id,id}; // SDL joystick IDs are per connection, never reused.
    {
      const std::lock_guard lock(m_);
      overflow=overflow_;overflow_=false;
      if(confirmed && id_==id){n=n_;std::copy_n(events_.begin(),n,pending.begin());}
      n_=0;id_=confirmed?id:0;
    }
    if (overflow) {
      if (auto out=lane_.Drop(bound_);out)sink(out);
      // Fail closed for this drain. Only a new neutral sample can rearm next frame.
      confirmed=false;
    }
    if (auto out=lane_.Bind({owner,want_native?Route::native:Route::steam_input_mouse,
                            pad,1.f,confirmed,foreground,accepts,false},now);out) sink(out);
    if(!confirmed){bound_={};return;}
    if(bound_!=owner || pad_!=pad) {
      bound_=owner;pad_=pad;
      lane_.OutsideNeutral(owner,neutral);
      return;
    }
    for(std::size_t i=0;i<n;++i) {
      const auto& e=pending[i];
      if(e.id!=id||seq_==std::numeric_limits<std::uint64_t>::max())continue;
      if(auto out=lane_.Read({owner,e.kind,e.pad,e.finger,e.stamp,++seq_,e.x,e.y},
                             SDL_GetTicksNS());out)sink(out);
    }
  }
 private:
  static bool SDLCALL Watch(void* userdata,SDL_Event* event) {
    const auto e=CapturedSdl::Parse(*event);
    if(!e.id||!e.stamp)return true;
    auto& self=*static_cast<SdlTrackpad*>(userdata);
    const std::lock_guard lock(self.m_);
    if(e.id!=self.id_)return true;
    if(self.n_==self.events_.size()) self.overflow_=true;
    else self.events_[self.n_++]=e;
    return true; // never filters input from SDL or other title handlers
  }
  std::mutex m_;
  std::array<CapturedSdl,96> events_{};
  std::size_t n_{};
  SDL_JoystickID id_{};
  bool watching_{},overflow_{};
  TrackpadMouse lane_;
  Owner bound_{};
  Pad pad_=Pad::right;
  std::uint64_t seq_{};
};
}

