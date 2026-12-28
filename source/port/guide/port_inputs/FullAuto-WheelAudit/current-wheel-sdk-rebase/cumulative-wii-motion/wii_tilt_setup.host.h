#pragma once
#include "attested_motion_lane.host.h"
#include "../../../FullAuto-WiiIrNavigation-QA/wii_tilt_wheel_calibration.h"

namespace full_auto::sdl_origin {
class WiiTiltSetup {
 public:
  enum class Step { Center, Left, Right, Complete };
  explicit WiiTiltSetup(MotionGrant exact):exact_(exact){}
  Step Next()const noexcept{return step_;}
  // Caller collects each position only on an explicit user action on the
  // setup screen. The resulting geometry has no gameplay authority.
  bool Capture(const MotionReport& s,std::uint64_t now) noexcept {
    using namespace full_auto::wii;
    if(!exact_||step_==Step::Complete||s.exact!=exact_||!s.capture_ms||
       s.capture_ms<=last_ms_||s.capture_ms>now||now-s.capture_ms>AttestedMotionLane::kFreshMs||
       !s.event_ns||s.event_ns<=last_event_)return false;
    last_ms_=s.capture_ms;last_event_=s.event_ns;
    const Accel sample{s.acceleration[0],s.acceleration[1],s.acceleration[2]};
    const auto g=Gravity(sample);
    if(!g)return false;
    if(step_==Step::Center){center_=sample;step_=Step::Left;return true;}
    if(step_==Step::Left){
      const auto c=Gravity(center_);
      if(!c||Dot(*c,*g)>.970||Dot(*c,*g)<.05)return false;
      left_=sample;step_=Step::Right;return true;
    }
    output_=Calibrate(center_,left_,sample);
    if(!output_)return false;
    step_=Step::Complete;return true;
  }
  const std::optional<full_auto::wii::TiltCalibration>& Finish()const noexcept{return output_;}
 private:
  MotionGrant exact_;
  Step step_{Step::Center};
  std::uint64_t last_ms_{},last_event_{};
  full_auto::wii::Accel center_,left_;
  std::optional<full_auto::wii::TiltCalibration> output_;
};
}
