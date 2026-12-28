#pragma once
#include "home_native_blank_fence.h"
#include <optional>
namespace full_auto::menu {
struct HomeSettingsClick {
  using Point=HomeNativeBlankFence::Point;
  struct Scene {
    std::uint32_t owner{},root{},thread{},control{},focus{};
    std::uint64_t view{};
    constexpr bool operator==(const Scene&) const = default;
    constexpr explicit operator bool() const {return owner&&root&&thread&&control&&focus&&view;}
  };
  struct Hold{Scene scene;Point p;std::uint64_t at;};
  bool held=false;
  std::optional<Hold> press{},queued{};
  constexpr void Cancel(){press.reset();queued.reset();} // retain paired release
  static constexpr bool Recent(std::uint64_t then,std::uint64_t now,std::uint64_t ttl){
    return then&&now>=then&&now-then<=ttl;
  }
  static constexpr bool Still(Point a,Point b){
    const auto x=a[0]-b[0],y=a[1]-b[1];
    return x*x+y*y<=.000064f;
  }
  constexpr bool Down(Scene s,Point p,std::uint64_t now){
    queued.reset();
    if(held)return true;
    if(!s||!now)return false;
    held=true;press=Hold{s,p,now};return true;
  }
  constexpr void Move(bool good,Point p){
    if(press&&(!good||!Still(press->p,p)))press.reset();
    if(queued&&(!good||!Still(queued->p,p)))queued.reset();
  }
  constexpr bool Up(Scene s,Point p,std::uint64_t now){
    if(!held)return false;
    held=false;
    if(press&&press->scene==s&&Still(press->p,p)&&Recent(press->at,now,400))
      queued=Hold{s,p,now};
    press.reset();return true;
  }
  constexpr bool Drain(Scene s,std::uint64_t now,bool caller,bool output,bool empty){
    if(!queued||!caller)return false;
    const auto k=*queued;queued.reset();
    return output&&empty&&s&&k.scene==s&&Recent(k.at,now,120);
  }
};
}

