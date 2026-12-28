#pragma once
#include "wii_ir_navigation.h"
#include <array>
#include <bit>
#include <charconv>
#include <cstddef>
#include <string>
#include <string_view>

namespace full_auto::wii {
struct CalibrationRead { float mx{},my{},span{},line{}; };
inline std::optional<CalibrationRead> CalibrationMark(const SensorRead& s) {
  std::array<SensorDot,2> dots {};
  unsigned n=0;
  for(const auto& p:s.dots) if(p.visible) {
    if(n>=2||!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.intensity)||
       p.x<0||p.x>1023||p.y<0||p.y>767||p.intensity<.10f||p.intensity>1)return {};
    dots[n++]=p;
  }
  if(n!=2)return {};
  const float dx=dots[0].x-dots[1].x,dy=dots[0].y-dots[1].y;
  const auto span=std::hypot(dx,dy);
  if(span<35||span>640)return {};
  const auto line=std::remainder(std::atan2(dy,dx),std::numbers::pi_v<float>);
  if(std::abs(line)>.50f)return {};
  return CalibrationRead{(dots[0].x+dots[1].x)*.5f,(dots[0].y+dots[1].y)*.5f,span,line};
}
class CalibrationSession {
  static constexpr unsigned need=12;
  SensorRoute route_{};
  std::uint64_t last_{},first_{};
  unsigned stage_{},samples_{};
  CalibrationRead sum_{},first_mark_{};
  std::array<CalibrationRead,4> saved_{};
  void ClearTarget(){samples_=0;first_=0;sum_={};first_mark_={};}
 public:
  // Present the highlighted point at the left, right, top, then bottom centerline.
  // Each target requires its own deliberate confirm. A calibration stream has no click output.
  void Start(SensorRoute route){*this={};route_=route;}
  unsigned Target() const {return stage_;}
  bool Collect(const SensorRead& s,std::uint64_t now,bool valid_owner) {
    if(!route_.device||!route_.generation||stage_>=saved_.size())return false;
    if(!valid_owner||s.route!=route_||!s.sample_ms||s.sample_ms<last_||s.sample_ms>now||now-s.sample_ms>85){
      ClearTarget();return false;
    }
    // Draw frames may share one recent sensor report. Do not count it twice
    // or discard a valid hold merely because rendering is faster than HID.
    if(s.sample_ms==last_)return samples_==need;
    if(last_&&s.sample_ms-last_>95)ClearTarget();
    last_=s.sample_ms;
    const auto sample=CalibrationMark(s);
    if(!sample){ClearTarget();return false;}
    if(!samples_){
      first_=s.sample_ms;first_mark_=*sample;
    }else if(std::abs(sample->mx-first_mark_.mx)>7||std::abs(sample->my-first_mark_.my)>7||
             std::abs(sample->span-first_mark_.span)>15||std::abs(sample->line-first_mark_.line)>.08f){
      ClearTarget();return false;
    }
    if(samples_>=need)return true;
    if(samples_+1==need&&s.sample_ms-first_<110)return false;
    sum_.mx+=sample->mx;sum_.my+=sample->my;sum_.span+=sample->span;sum_.line+=sample->line;
    ++samples_;
    return samples_==need;
  }
  bool Confirm(std::uint64_t now){
    if(stage_>=saved_.size()||samples_!=need)return false;
    if(now<last_||now-last_>85){ClearTarget();return false;}
    saved_[stage_++]={sum_.mx/need,sum_.my/need,sum_.span/need,sum_.line/need};
    ClearTarget();return true;
  }
  std::optional<IrCalibration> Completed() const {
    if(stage_!=saved_.size())return {};
    // Opposite targets on one axis must have broadly the same cross-axis position.
    if(std::abs(saved_[0].my-saved_[1].my)>56||std::abs(saved_[2].mx-saved_[3].mx)>56)return {};
    float span{},angle{};
    for(const auto& s:saved_) {
      if(std::abs(s.span-saved_[0].span)>saved_[0].span*.25f||
         std::abs(s.line-saved_[0].line)>.13f) return {};
      span+=s.span;angle+=s.line;
    }
    IrCalibration c{saved_[0].mx,saved_[1].mx,saved_[2].my,saved_[3].my,angle/4,span/4,route_.device};
    if(!Valid(c))return {};
    return c;
  }
};

// Serialize only calibration for an already verified local profile and stable device.
// This codec does not open the player's real config and the device id is not sent online.
inline std::string Encode(const IrCalibration& c,std::uint64_t local_profile) {
  if(!local_profile||!Valid(c))return {};
  std::string s="wii-ir-v1";
  auto emit=[&](std::uint64_t v){
    std::array<char,17> temp{};
    const auto x=std::to_chars(temp.data(),temp.data()+temp.size(),v,16);
    s.push_back(':');s.append(temp.data(),x.ptr);
  };
  emit(local_profile);emit(c.configured_device);
  for(auto f:{c.screen_left,c.screen_right,c.screen_top,c.screen_bottom,c.level_line_radians,c.typical_bar_span})
    emit(std::bit_cast<std::uint32_t>(f));
  return s;
}
inline std::optional<IrCalibration> Decode(std::string_view s,std::uint64_t profile,std::uint64_t device) {
  constexpr std::string_view prefix="wii-ir-v1:";
  if(!profile||!device||s.size()>128||!s.starts_with(prefix))return {};
  s.remove_prefix(prefix.size());
  std::array<std::uint64_t,8> vals{};
  for(unsigned i=0;i<vals.size();++i){
    const auto mark=s.find(':');
    if((i+1==vals.size())!=(mark==std::string_view::npos))return {};
    const auto token=s.substr(0,mark);
    if(token.empty()||token.size()>16)return {};
    const auto x=std::from_chars(token.data(),token.data()+token.size(),vals[i],16);
    if(x.ec!=std::errc{}||x.ptr!=token.data()+token.size())return {};
    if(mark!=std::string_view::npos)s.remove_prefix(mark+1);
  }
  if(vals[0]!=profile||vals[1]!=device)return {};
  for(unsigned i=2;i<vals.size();++i)if(vals[i]>UINT32_MAX)return {};
  auto F=[&](unsigned i){return std::bit_cast<float>(static_cast<std::uint32_t>(vals[i]));};
  IrCalibration c{F(2),F(3),F(4),F(5),F(6),F(7),device};
  if(!Valid(c))return {};
  return c;
}
}

