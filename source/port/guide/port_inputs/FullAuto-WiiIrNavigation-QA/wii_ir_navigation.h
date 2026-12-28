#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>

namespace full_auto::wii {
struct SensorRoute {
  std::uint64_t device{}, generation{};
  friend bool operator==(SensorRoute,SensorRoute)=default;
};
struct SensorDot {float x{},y{},intensity{}; bool visible{};};
struct SensorRead {
  SensorRoute route{};
  std::uint64_t sample_ms{};
  std::array<SensorDot,4> dots{};
};
struct IrCalibration {
  // Ordered by where the user points. Left-to-right may be reversed by the camera.
  float screen_left{},screen_right{},screen_top{},screen_bottom{};
  float level_line_radians{}, typical_bar_span{};
  std::uint64_t configured_device{};
};
struct IrPointer {float x{},y{},tilt_degrees{};};

inline bool Valid(const IrCalibration& c) {
  const auto in=[](float a,float lo,float hi){return std::isfinite(a)&&lo<=a&&a<=hi;};
  return c.configured_device &&
    in(c.screen_left,0,1023)&&in(c.screen_right,0,1023)&&
    in(c.screen_top,0,767)&&in(c.screen_bottom,0,767)&&
    std::abs(c.screen_right-c.screen_left)>=100&&std::abs(c.screen_bottom-c.screen_top)>=80&&
    in(c.typical_bar_span,35,640)&&in(c.level_line_radians,-std::numbers::pi_v<float>,std::numbers::pi_v<float>);
}

class IrNavigation {
 public:
  // Binding a new authoritative route invalidates prior samples, including same hardware reconnect.
  void Attach(SensorRoute route) { route_=route; last_=0; }
  void Detach(SensorRoute live) { if(live==route_)Attach({}); }
  std::optional<IrPointer> Frame(const IrCalibration& cal,const SensorRead& s,std::uint64_t now,
                                 bool settings_enabled,bool active_ui,bool conflicting_pointer) {
    if(!settings_enabled||!active_ui||conflicting_pointer||!route_.device||!route_.generation||
       s.route!=route_||!s.sample_ms||s.sample_ms<=last_||s.sample_ms>now||now-s.sample_ms>85||
       cal.configured_device!=route_.device||!Valid(cal))return {};
    last_=s.sample_ms; // Consume invalid-new reports rather than allowing an older good pose to win.
    std::array<SensorDot,2> marks{};
    unsigned n=0;
    for(auto dot:s.dots) {
      if(!dot.visible)continue;
      if(n==marks.size()||!std::isfinite(dot.x)||!std::isfinite(dot.y)||!std::isfinite(dot.intensity)||
         dot.x<0||dot.y<0||dot.x>1023||dot.y>767||dot.intensity<=0||dot.intensity>1)return {};
      marks[n++]=dot;
    }
    if(n!=marks.size()||std::min(marks[0].intensity,marks[1].intensity)<.10f)return {};
    const float dx=marks[1].x-marks[0].x, dy=marks[1].y-marks[0].y;
    const float bar=std::hypot(dx,dy);
    if(bar<cal.typical_bar_span*.55f||bar>cal.typical_bar_span*1.65f)return {};
    const float mx=(marks[0].x+marks[1].x)*.5f,my=(marks[0].y+marks[1].y)*.5f;
    const float x=(mx-cal.screen_left)/(cal.screen_right-cal.screen_left);
    const float y=(my-cal.screen_top)/(cal.screen_bottom-cal.screen_top);
    if(x<-.04f||y<-.04f||x>1.04f||y>1.04f)return {};
    constexpr float pi=std::numbers::pi_v<float>;
    const float angle=std::remainder(std::atan2(dy,dx)-cal.level_line_radians,pi)*180.f/pi;
    if(!std::isfinite(angle)||std::abs(angle)>68)return {};
    return IrPointer{std::clamp(x,0.f,1.f),std::clamp(y,0.f,1.f),std::clamp(angle,-50.f,50.f)};
  }
 private:
  SensorRoute route_{};
  std::uint64_t last_{};
};
}

