#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace recomp::steam_pad {
enum class Route { off, steam_input_mouse, native };
enum class Pad : std::uint8_t { left=0,right=1 };
enum class Kind : std::uint8_t { touch_down, motion, touch_up, click_down, click_up };
enum class Edge : std::uint8_t { none, down, up, cancel };
struct Owner {
  std::uint64_t view{},source{},connection{},device{};
  friend bool operator==(Owner,Owner)=default;
  explicit operator bool() const noexcept {return view&&source&&connection&&device;}
};
struct Binding {
  Owner owner{};
  Route route{};
  Pad active=Pad::right;
  float sensitivity=1.f;
  bool confirmed_pad{},foreground{},accepts_pointer{},platform_mouse_already_present{};
};
struct Event {
  Owner owner{};
  Kind kind{};
  Pad pad{};
  unsigned finger{};
  std::uint64_t at_ns{},sequence{};
  float x{},y{};
};
struct Pointer {
  float x{},y{};
  Edge click{};
  explicit operator bool()const noexcept {return x!=0||y!=0||click!=Edge::none;}
};
class TrackpadMouse {
 public:
  Pointer Bind(const Binding& next,std::uint64_t now) {
    const bool eligible=now&&next.owner&&next.route==Route::native&&
      next.confirmed_pad&&next.foreground&&next.accepts_pointer&&!next.platform_mouse_already_present&&
      (next.active==Pad::right||next.active==Pad::left)&&
      std::isfinite(next.sensitivity)&&next.sensitivity>=.25f&&next.sensitivity<=4.f;
    if(!eligible) {
      auto out=Withdraw();
      binding_={};
      return out;
    }
    const bool same=bound_&&binding_.owner==next.owner&&binding_.active==next.active;
    Pointer out;
    if(!same){
      out=Withdraw();
      time_=sequence_=0;
      began_=now;
    }
    binding_=next;bound_=true;
    return out;
  }
  Pointer Drop(Owner device) {
    if(!bound_||binding_.owner!=device)return {};
    return Withdraw();
  }
  Pointer Read(const Event& e, std::uint64_t now) {
    if(!bound_||binding_.owner!=e.owner||e.pad!=binding_.active||e.finger||
       !e.sequence||e.sequence<=sequence_||!e.at_ns||e.at_ns<began_||e.at_ns<time_||e.at_ns>now||
       now-e.at_ns>100000000)return {};
    sequence_=e.sequence;time_=e.at_ns;
    switch(e.kind){
      case Kind::touch_down:
        if(!Okay(e.x)||!Okay(e.y))return CancelTouch();
        touched_=true;x_=e.x;y_=e.y;return {};
      case Kind::touch_up:
        touched_=false;
        return {};  // keep the press until click-up or authority revocation
      case Kind::motion:{
        if(!Okay(e.x)||!Okay(e.y))return CancelTouch();
        if(!touched_)return {};
        const float dx=e.x-x_,dy=e.y-y_;
        x_=e.x;y_=e.y;
        // A missed lift should re-anchor rather than throw the on-screen cursor.
        if(std::abs(dx)>.35f || std::abs(dy)>.35f)return {};
        const float rate=720.f*binding_.sensitivity;
        return {Noise(dx)*rate,Noise(dy)*rate,Edge::none};
      }
      case Kind::click_down:
        if(clicking_)return {};
        // Does not require a touch-down first. The hardware reports a click
        // just before its touch packet on some paths, and the pointer can
        // already be over an eligible menu control without a new motion.
        if(!click_armed_)return {};
        clicking_=true;return {0,0,Edge::down};
      case Kind::click_up:
        click_armed_=true;
        if(!clicking_)return {};
        clicking_=false;return {0,0,Edge::up};
    }
    return {};
  }
  // On a proven initial connection/reconnect the hardware reports button up,
  // not a stale queued click. Never arm a held pad from a different view.
  bool OutsideNeutral(Owner owner,bool button_up){
    if(!bound_||binding_.owner!=owner||!button_up)return false;
    click_armed_=true;
    return true;
  }
 private:
  static bool Okay(float x) noexcept {return std::isfinite(x)&&x>=0&&x<=1;}
  static float Noise(float x) noexcept {return std::abs(x)<.0004f?0:x;}
  Pointer CancelTouch() noexcept {
    touched_=false;
    if(!clicking_)return {};
    clicking_=false;click_armed_=false;
    return {0,0,Edge::cancel};
  }
  Pointer Withdraw() noexcept {
    auto out=CancelTouch();
    bound_=false;click_armed_=false;
    return out;
  }
  Binding binding_{};
  std::uint64_t began_{},time_{},sequence_{};
  float x_{},y_{};
  bool bound_{},touched_{},clicking_{},click_armed_{};
};
}

