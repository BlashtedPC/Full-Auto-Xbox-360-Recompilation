#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
namespace full_auto::pedals {
struct AxisEndpoint {
  std::int16_t rest{},pressed{};
  std::uint16_t rest_deadzone_q15{655}, pressed_deadzone_q15{328};
  constexpr int Span() const noexcept{return int(pressed)-int(rest);}
  constexpr bool Usable() const noexcept {
    return (Span()>=8192||Span()<=-8192)&&rest_deadzone_q15<=6553&&
      pressed_deadzone_q15<=6553&&int(rest_deadzone_q15)+int(pressed_deadzone_q15)<=8000;
  }
};
inline std::optional<std::uint8_t> CalibrateAxis(AxisEndpoint e,std::int16_t reading) noexcept {
  if(!e.Usable())return {};
  const auto span=e.Span();
  const int forward=span>0?int(reading)-int(e.rest):int(e.rest)-int(reading);
  const auto q15=std::clamp(int((std::int64_t(forward)*32767)/(span>0?span:-span)),0,32767);
  const int active=32767-e.rest_deadzone_q15-e.pressed_deadzone_q15;
  const int moved=std::clamp(q15-int(e.rest_deadzone_q15),0,active);
  return static_cast<std::uint8_t>((moved*255+active/2)/active);
}
struct RawPedalOwner {
  std::uint64_t identity{},discovery{};
  friend constexpr bool operator==(const RawPedalOwner&,const RawPedalOwner&)=default;
  constexpr bool Bound()const noexcept {return identity&&discovery;}
};
struct PedalCalibration {
  RawPedalOwner owner;
  std::uint8_t brake_axis{}, throttle_axis{};
  AxisEndpoint brake,throttle;
};
struct IndependentPedalAxes {std::uint8_t brake{},throttle{};};
inline std::optional<IndependentPedalAxes> ReadIndependentRawPedals(PedalCalibration cal,RawPedalOwner current,
      const std::array<std::int16_t,16>& axes,unsigned count,bool device_attested)noexcept{
  if(!device_attested||!current.Bound()||current!=cal.owner||!count||count>axes.size()||
     cal.brake_axis==cal.throttle_axis||cal.brake_axis>=count||cal.throttle_axis>=count)return {};
  const auto brake=CalibrateAxis(cal.brake,axes[cal.brake_axis]);
  const auto gas=CalibrateAxis(cal.throttle,axes[cal.throttle_axis]);
  if(!brake||!gas)return {};
  return IndependentPedalAxes{*brake,*gas};
}
}
