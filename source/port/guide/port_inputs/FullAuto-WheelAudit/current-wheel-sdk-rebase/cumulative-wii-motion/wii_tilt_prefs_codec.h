#pragma once
#include "../../../FullAuto-WiiIrNavigation-QA/wii_tilt_wheel_calibration.h"
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>

namespace full_auto::sdl_origin {
struct StableBareWii {
  std::uint16_t vendor{},product{};
  std::string serial;
  bool Valid()const noexcept {
    if(vendor!=0x057e||(product!=0x0306&&product!=0x0330)||serial.size()<4||serial.size()>96)
      return false;
    bool content=false;
    for(unsigned char c:serial){
      if(c<32||c>=127)return false;
      if(c!=' '&&c!='0'&&c!='-'&&c!=':'&&c!='_')content=true;
    }
    return content;
  }
  friend bool operator==(const StableBareWii&,const StableBareWii&)=default;
};
struct SavedWiiTilt {
  std::uint64_t profile{};
  StableBareWii device;
  full_auto::wii::TiltCalibration geometry;
  bool Valid()const noexcept{return profile&&device.Valid()&&full_auto::wii::ValidTiltCalibration(geometry);}
};
inline std::optional<std::string> EncodeWiiTilt(const SavedWiiTilt& value) {
  if(!value.Valid())return {};
  std::ostringstream out;
  out.imbue(std::locale::classic());
  const auto& g=value.geometry;
  out<<std::setprecision(std::numeric_limits<double>::max_digits10)
     <<"full-auto-wii-tilt-v1 "<<value.profile<<' '<<value.device.vendor<<' '<<value.device.product<<' '
     <<std::quoted(value.device.serial)<<' '<<g.axis.x<<' '<<g.axis.y<<' '<<g.axis.z<<' '
     <<g.side.x<<' '<<g.side.y<<' '<<g.side.z<<' '<<g.negative<<' '<<g.positive<<'\n';
  return out.str();
}
inline std::optional<full_auto::wii::TiltCalibration> DecodeWiiTilt(
    std::string_view text,std::uint64_t expected_profile,const StableBareWii& expected_device) {
  if(!expected_profile||!expected_device.Valid()||text.empty()||text.size()>416||
     text.find('\0')!=std::string_view::npos||text.front()!='f'||text.back()!='\n')return {};
  std::istringstream in{std::string(text)};
  in.imbue(std::locale::classic());
  SavedWiiTilt v;std::string tag;
  unsigned vendor{},product{};
  if(!(in>>tag>>v.profile>>vendor>>product)||tag!="full-auto-wii-tilt-v1"||
     v.profile!=expected_profile||vendor!=expected_device.vendor||product!=expected_device.product)return {};
  v.device.vendor=static_cast<std::uint16_t>(vendor);v.device.product=static_cast<std::uint16_t>(product);
  in>>std::ws;
  if(in.peek()!='"'||!(in>>std::quoted(v.device.serial))||v.device!=expected_device)return {};
  auto& g=v.geometry;
  if(!(in>>g.axis.x>>g.axis.y>>g.axis.z>>g.side.x>>g.side.y>>g.side.z>>g.negative>>g.positive)||!v.Valid())return {};
  in>>std::ws;
  return in.eof()?std::optional{g}:std::nullopt;
}
}
