#pragma once
#include "attested_motion_lane.host.h"
#include "../../../FullAuto-WiiIrNavigation-QA/wii_tilt_wheel_calibration.h"

namespace full_auto::sdl_origin {
// Owner-lane adapter. It cannot send output packets or edit guest state.
// The input callback may consume a published axis only after independent
// per-read ownership validation. Explicit stock axes retain precedence.
class AttestedWiiSteering {
 public:
  bool Bind(MotionGrant grant,std::uint64_t profile,std::uint64_t now,
            const full_auto::wii::TiltCalibration& calibrated) {
    if(!grant||!profile||!now||!full_auto::wii::ValidTiltCalibration(calibrated))return false;
    if(exact_&&(grant.session<exact_.session||
       (grant.session==exact_.session&&grant.revision<=exact_.revision)))return false;
    if(!wheel_.Configure({grant.instance,grant.connection},calibrated))return false;
    exact_=grant;profile_=profile;armed_after_=now;last_event_=0;return true;
  }
  std::optional<std::int16_t> Consume(const MotionReport& sample,MotionGrant accepted,
      std::uint64_t profile,std::uint64_t now,bool allow,bool stock_axis_active) noexcept {
    if(!accepted||accepted!=exact_||profile!=profile_)return {};
    if(!allow||stock_axis_active){
      armed_after_=std::max(armed_after_,now);wheel_.Reset();return {};
    }
    if(sample.exact!=exact_||!sample.capture_ms||sample.capture_ms<=armed_after_||
       sample.capture_ms>now||now-sample.capture_ms>AttestedMotionLane::kFreshMs||
       !sample.event_ns||sample.event_ns<=last_event_)return {};
    last_event_=sample.event_ns;
    const auto& a=sample.acceleration;
    const auto steer=wheel_.Update({{accepted.instance,accepted.connection},sample.capture_ms,
        {a[0],a[1],a[2]}},now,true,true,false);
    if(!steer)return {};
    return static_cast<std::int16_t>(std::lround(std::clamp(*steer,-1.0,1.0)*32767.0));
  }
 private:
  MotionGrant exact_{};
  std::uint64_t profile_{},armed_after_{},last_event_{};
  full_auto::wii::TiltWheel wheel_;
};
}
