#pragma once
#include "wii_ir_calibration.h"
#include <algorithm>

namespace full_auto::wii {
struct StableIrIdentity {
  std::uint16_t vendor{},product{};
  std::string serial;
  bool Valid()const {
    return vendor==0x057e&&(product==0x0306||product==0x0330)&&serial.size()>=6&&serial.size()<=96&&
           std::ranges::all_of(serial,[](unsigned char ch){return ch>=0x21&&ch<=0x7e;})&&
           std::ranges::any_of(serial,[](unsigned char ch){
             return ch!='0'&&ch!=':'&&ch!='-'&&ch!='_'&&ch!='.';
           });
  }
};
inline std::string IrSerialMark(const StableIrIdentity& id) {
  if(!id.Valid())return {};
  constexpr char hex[]="0123456789abcdef";
  std::string result=id.product==0x0306?"057e0306:":"057e0330:";
  result.reserve(result.size()+2*id.serial.size());
  for(const unsigned char v:id.serial){result+=hex[v>>4];result+=hex[v&15];}
  return result;
}
// The file itself is sealed by Windows; these are private bytes, not a
// settings value to log, transmit, or include in release diagnostics.
inline std::optional<std::string> EncodeProtectedIrCalibration(
    const IrCalibration& engine,SensorRoute route,std::uint64_t profile,const StableIrIdentity& id) {
  if(!route.device||!route.generation||!profile||engine.configured_device!=route.device||
     !Valid(engine)||!id.Valid())return {};
  IrCalibration saved=engine;
  saved.configured_device=1; // No connection-local identifiers on disk.
  const auto content=Encode(saved,profile);
  if(content.empty())return {};
  return "full-auto-ir-private-1\n"+IrSerialMark(id)+"\n"+content;
}
inline std::optional<IrCalibration> DecodeProtectedIrCalibration(
    std::string_view s,SensorRoute selected,std::uint64_t profile,const StableIrIdentity& id) {
  if(!selected.device||!selected.generation||!profile||!id.Valid()||s.size()>400)return {};
  constexpr std::string_view version="full-auto-ir-private-1\n";
  if(!s.starts_with(version))return {};
  s.remove_prefix(version.size());
  const auto end=s.find('\n');
  if(end==s.npos||s.substr(0,end)!=IrSerialMark(id))return {};
  auto c=Decode(s.substr(end+1),profile,1);
  if(c)c->configured_device=selected.device;
  return c;
}
}