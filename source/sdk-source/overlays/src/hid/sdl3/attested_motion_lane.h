#pragma once
#include "full_auto_sdl_origin.h"
#include <array>
#include <cmath>
#include <optional>

namespace full_auto::sdl_origin {
struct MotionGrant {
  std::uint64_t pad{},connection{},session{},revision{};
  std::uint32_t instance{};
  explicit operator bool() const noexcept {
    return pad&&connection&&session&&revision&&instance;
  }
  friend bool operator==(MotionGrant,MotionGrant)=default;
};
struct MotionReport {
  MotionGrant exact;
  std::uint64_t capture_ms{},event_ns{};
  std::array<float,3> acceleration{};
};
// One lease per current driver/device slot. The owner sees no SDL handle
// and cannot choose another device's sample. The caller serializes this on
// the same lane as origin refresh, device removal and event drain.
class AttestedMotionLane {
 public:
  static constexpr std::uint64_t kLeaseMs=120, kFreshMs=85, kFreshNs=kFreshMs*1000000;
  void Sync(const OriginV1& descriptor) noexcept {
    if(!IsWheelRemote(descriptor)) { Close(); return; }
    const Connection now{descriptor.pad,descriptor.connection,descriptor.instance};
    if(now==device_)return;
    if(now.connection<=retired_||now.connection<=device_.connection)return;
    Clear();
    if(device_.connection>retired_)retired_=device_.connection;
    device_=now;
  }
  bool Arm(MotionGrant request,std::uint64_t at,std::uint64_t sdl_now) noexcept {
    if(!Owns(request)||!at||!sdl_now||at<last_call_||request.session<high_session_||
       (request.session==high_session_&&request.revision<high_revision_))return false;
    if(request.session==high_session_&&request.revision==high_revision_&&active_!=request)
      return false; // A revoked/inactive generation is irreversible.
    if(active_!=request){
      high_session_=request.session;high_revision_=request.revision;
      active_=request;event_after_=sdl_now;sample_.reset();
    }
    armed_at_=last_call_=at;
    return true;
  }
  void Withdraw(MotionGrant request) noexcept { if(active_==request)Clear(); }
  void Close() noexcept {
    if(device_.connection>retired_)retired_=device_.connection;
    device_={};
    Clear();
  }
  bool Enabled(std::uint64_t at) noexcept {
    if(!active_||!at||at<last_call_||at<armed_at_||at-armed_at_>kLeaseMs){
      Clear();return false;
    }
    last_call_=at;
    return true;
  }
  bool Feed(std::uint32_t instance,std::uint64_t event_ns,
            std::uint64_t sdl_now,std::uint64_t at,std::array<float,3> accel) noexcept {
    if(instance!=device_.instance||!Enabled(at)||!event_ns||event_ns<=event_after_||
       event_ns>sdl_now||sdl_now-event_ns>kFreshNs)return false;
    event_after_=event_ns;
    sample_.reset(); // A newer invalid sample cannot leave a stale tilt.
    if(!std::isfinite(accel[0])||!std::isfinite(accel[1])||!std::isfinite(accel[2]))return false;
    const double n=double(accel[0])*accel[0]+double(accel[1])*accel[1]+double(accel[2])*accel[2];
    if(n<.3*9.80665*9.80665||n>2.1*9.80665*9.80665)return false;
    const auto age=(sdl_now-event_ns+999999)/1000000;
    if(at<=age)return false;
    sample_=MotionReport{active_,at-age,event_ns,accel};return true;
  }
  std::optional<MotionReport> Read(MotionGrant caller,std::uint64_t at) noexcept {
    if(!caller||caller!=active_||!Enabled(at)||!sample_||
       at<sample_->capture_ms||at-sample_->capture_ms>kFreshMs)return {};
    return sample_;
  }
 private:
  struct Connection {
    std::uint64_t pad{},connection{};
    std::uint32_t instance{};
    friend bool operator==(Connection,Connection)=default;
  };
  static bool IsWheelRemote(const OriginV1& d) noexcept {
    return d.bytes==sizeof(d)&&d.version==kSchema&&d.pad&&d.instance&&d.connection&&
      d.vendor==0x057e&&(d.product==0x0306||d.product==0x0330)&&
      (d.capabilities&(Motion|kWiiScopeMask|HasVirtualTransport))==(Motion|WiiBare);
  }
  bool Owns(MotionGrant g) const noexcept {
    return g&&g.pad==device_.pad&&g.connection==device_.connection&&g.instance==device_.instance;
  }
  void Clear() noexcept {active_={};armed_at_=event_after_=0;sample_.reset();}
  Connection device_{};
  MotionGrant active_{};
  std::optional<MotionReport> sample_;
  std::uint64_t armed_at_{},event_after_{},high_session_{},high_revision_{},
                last_call_{},retired_{};
};
}
