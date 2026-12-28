#pragma once
#include "wii_ir_navigation.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
namespace full_auto::wii {
struct Accel {double x{},y{},z{};};
constexpr double Dot(Accel a,Accel b){return a.x*b.x+a.y*b.y+a.z*b.z;}
constexpr Accel Multiply(Accel a,double s){return {a.x*s,a.y*s,a.z*s};}
constexpr Accel Difference(Accel a,Accel b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline std::optional<Accel> Gravity(Accel a){
  constexpr double earth=9.80665;
  const auto squares=Dot(a,a);
  if(!std::isfinite(squares)||squares<(earth*.7)*(earth*.7)||squares>(earth*1.25)*(earth*1.25))return {};
  return Multiply(a,1/std::sqrt(squares));
}
struct TiltCalibration {Accel axis,side;double negative{},positive{};};
inline bool ValidTiltCalibration(const TiltCalibration& c) {
  const auto axis_length=Dot(c.axis,c.axis),side_length=Dot(c.side,c.side);
  const auto orthogonal=Dot(c.axis,c.side);
  return std::isfinite(axis_length)&&std::abs(axis_length-1.0)<=.025&&
      std::isfinite(side_length)&&std::abs(side_length-1.0)<=.025&&
      std::isfinite(orthogonal)&&std::abs(orthogonal)<=.025&&
      std::isfinite(c.negative)&&c.negative>=-1.50&&c.negative<=-.24&&
      std::isfinite(c.positive)&&c.positive>=.24&&c.positive<=1.50;
}
inline std::optional<TiltCalibration> Calibrate(Accel centered,Accel turned_left,Accel turned_right){
  const auto a=Gravity(centered),l=Gravity(turned_left),r=Gravity(turned_right);
  if(!a||!l||!r)return {};
  const auto component=Difference(*r,Multiply(*a,Dot(*a,*r)));
  const auto amount=std::sqrt(Dot(component,component));
  if(amount<.23)return {};
  const auto side=Multiply(component,1/amount);
  const auto angle=[&](Accel g){return std::atan2(Dot(g,side),Dot(g,*a));};
  const auto neg=angle(*l),pos=angle(*r);
  const double coplanarity=Dot(*l,side)*Dot(*l,side)+Dot(*l,*a)*Dot(*l,*a);
  if(neg>-.24||neg< -1.50||pos<.24||pos>1.50||coplanarity<.87)return {};
  return TiltCalibration{*a,side,neg,pos};
}
struct TiltSample {SensorRoute route;std::uint64_t at_ms{};Accel acceleration;};
class TiltWheel {
 public:
  bool Configure(SensorRoute current,TiltCalibration c){
    if(!current.device||!current.generation||!ValidTiltCalibration(c))return false;
    current_=current;cal_=c;seen_=0;Reset();return true;
  }
  void Reset(){last_=0;fresh_=false;out_=0;}
  std::optional<double> Update(const TiltSample& s,std::uint64_t now,bool driving,bool enabled,
                               bool explicit_other_axis) {
    if(!driving||!enabled||explicit_other_axis||!current_.device||!current_.generation){
      if(s.route==current_&&s.at_ms<=now)seen_=std::max(seen_,s.at_ms);
      Reset();return {};
    }
    if(s.route!=current_||!s.at_ms||s.at_ms>now||now-s.at_ms>85){
      if(fresh_&&(now<last_||now-last_>85))Reset();
      return {};
    }
    if(seen_>=s.at_ms)return {};
    seen_=s.at_ms;
    const auto g=Gravity(s.acceleration);
    if(!g){Reset();return {};}
    const auto x=Dot(*g,cal_.axis),y=Dot(*g,cal_.side);
    if(x*x+y*y<.75||!std::isfinite(x)||!std::isfinite(y)||
       !std::isfinite(cal_.negative)||!std::isfinite(cal_.positive)||
       cal_.negative>-.24||cal_.positive<.24){Reset();return {};}
    const auto a=std::atan2(y,x);
    // A flip is not evidence for either steering direction.
    if(std::abs(a)>1.75){Reset();return {};}
    const auto normal=std::clamp(a/(a<0?-cal_.negative:cal_.positive),-1.0,1.0);
    constexpr double dead=.045;
    const double goal=std::abs(normal)<=dead?0:std::copysign((std::abs(normal)-dead)/(1-dead),normal);
    if(!fresh_ || s.at_ms-last_>85)out_=goal;
    else out_+=(goal-out_)*(1-std::exp(-double(s.at_ms-last_)/35.0));
    fresh_=true;last_=s.at_ms;
    return out_;
  }
  double SteeringOrNeutral(std::uint64_t now,bool driving,bool enabled,bool competing_axis) const {
    return driving&&enabled&&!competing_axis&&fresh_&&now>=last_&&now-last_<=85?out_:0;
  }
 private:
  SensorRoute current_{};
  TiltCalibration cal_{};
  std::uint64_t last_{},seen_{};
  bool fresh_{};
  double out_{};
};
}
