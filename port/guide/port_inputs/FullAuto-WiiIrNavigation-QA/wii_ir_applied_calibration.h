#pragma once
#include "wii_ir_navigation.h"

namespace full_auto::wii {
class AppliedIrCalibration {
 public:
  bool Apply(SensorRoute route,std::uint64_t profile,std::uint64_t title,const IrCalibration& value) {
    if(!route.device||!route.generation||!profile||!title||
       !Valid(value)||value.configured_device!=route.device)return false;
    route_=route;profile_=profile;title_=title;value_=value;return true;
  }
  const IrCalibration* Get(SensorRoute route,std::uint64_t profile,std::uint64_t title)const {
    return value_&&route==route_&&profile==profile_&&title==title_?&*value_:nullptr;
  }
  SensorRoute Route(std::uint64_t profile,std::uint64_t title)const {
    return value_&&profile==profile_&&title==title_?route_:SensorRoute{};
  }
  void Forget(){*this={};}
 private:
  SensorRoute route_{};
  std::uint64_t profile_{},title_{};
  std::optional<IrCalibration> value_;
};
}