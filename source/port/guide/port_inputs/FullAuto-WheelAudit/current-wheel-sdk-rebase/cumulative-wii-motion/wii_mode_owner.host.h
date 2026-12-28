#pragma once
#include "wii_motion_owner.host.h"

namespace full_auto::sdl_origin {
enum class WiiUse { None, Calibration, Drive };
struct WiiUseRequest {
  MotionGrant device; // session from exact title; revision is minted here
  std::uint64_t player{},race{};
  bool foreground{},guide_visible{},guide_calibrating{},solo_race{},tilt_enabled{};
};
template<class Owner>
class WiiModeOwner {
 public:
  explicit WiiModeOwner(Owner& owner):owner_(owner){}
  ~WiiModeOwner(){Off();}
  WiiModeOwner(const WiiModeOwner&)=delete;
  WiiModeOwner& operator=(const WiiModeOwner&)=delete;
  WiiUse Use()const noexcept{return kind_;}
  MotionGrant Grant()const noexcept{return bound_;}
  bool Change(const WiiUseRequest& r) noexcept {
    if(r.device.session&&r.device.session<high_title_)return false;
    const auto kind=Choose(r);
    if(kind==WiiUse::None){Off();return false;}
    const bool same=kind_==kind&&r.device.session==bound_.session&&r.device.pad==bound_.pad&&
        r.device.connection==bound_.connection&&r.device.instance==bound_.instance&&
        r.player==player_&&(kind!=WiiUse::Drive||r.race==race_);
    if(same){
      if(owner_.Arm(bound_))return true;
      Off();return false;
    }
    Off(); // stop the other use before allowing even a valid replacement
    if(revision_==UINT64_MAX||r.device.session<high_title_)return false;
    auto grant=r.device;grant.revision=++revision_;
    if(!owner_.Arm(grant))return false;
    high_title_=grant.session;
    bound_=grant;kind_=kind;player_=r.player;race_=r.race;return true;
  }
  std::optional<MotionReport> Read(WiiUse expected,std::uint64_t now) {
    if(expected==WiiUse::None||expected!=kind_)return {};
    return owner_.Read(bound_,now);
  }
  void Off() noexcept {
    if(kind_!=WiiUse::None)owner_.Withdraw();
    bound_={};player_=race_=0;kind_=WiiUse::None;
  }
 private:
  static WiiUse Choose(const WiiUseRequest& r)noexcept {
    if(!r.device.session||!r.device.pad||!r.device.connection||!r.device.instance||
       !r.player||!r.foreground)return WiiUse::None;
    if(r.guide_visible)return r.guide_calibrating?WiiUse::Calibration:WiiUse::None;
    if(r.guide_calibrating||!r.solo_race||!r.race||!r.tilt_enabled)return WiiUse::None;
    return WiiUse::Drive;
  }
  Owner& owner_;
  MotionGrant bound_{};
  std::uint64_t revision_{},high_title_{},player_{},race_{};
  WiiUse kind_{WiiUse::None};
};
}
