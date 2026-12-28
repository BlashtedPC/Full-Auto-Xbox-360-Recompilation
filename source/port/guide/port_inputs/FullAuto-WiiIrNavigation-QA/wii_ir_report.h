#pragma once
#include "wii_ir_navigation.h"
#include <span>
namespace full_auto::wii {
enum class DeviceReportFraming { HidReportId, BluetoothInterrupt };
struct IrRemoteButtons { bool a{},home{},left{},right{},up{},down{}; };
struct MotionIrReport {
  SensorRead camera{};
  std::array<std::uint8_t,4> extent{}; // 0 means not provided or zero area; no brightness is inferred.
  bool extension_present{}, acceleration_present{};
  std::uint8_t id{};
  IrRemoteButtons buttons{};
};
// Protocol facts are documented in xwiimote/doc/PROTOCOL and the Linux Wii HID driver.
// Caller owns the already authenticated local Wii route and passes exactly the received bytes.
// This implementation sends nothing and never controls the hardware report mode.
inline std::optional<MotionIrReport> ReadMotionIr(std::span<const std::uint8_t> wire,
    DeviceReportFraming framing,SensorRoute route,std::uint64_t timestamp) {
  if(!route.device||!route.generation||!timestamp||wire.empty())return {};
  if(framing==DeviceReportFraming::BluetoothInterrupt){
    if(wire.front()!=0xa1||wire.size()<2)return {};
    wire=wire.subspan(1);
  }else if(framing!=DeviceReportFraming::HidReportId)return {};
  const auto mode=wire.front();
  const bool extended=mode==0x33, basic=mode==0x36||mode==0x37;
  if((!extended&&!basic)||(wire.size()!=(extended?18u:22u)))return {};
  const auto ir=wire.subspan(mode==0x36?3u:6u,extended?12u:10u);
  MotionIrReport result{};
  result.camera.route=route;
  result.camera.sample_ms=timestamp;
  result.extension_present=basic;result.acceleration_present=mode!=0x36;result.id=mode;
  result.buttons={bool(wire[2]&0x08),bool(wire[2]&0x80),bool(wire[1]&0x01),
                  bool(wire[1]&0x02),bool(wire[1]&0x08),bool(wire[1]&0x04)};
  auto dot=[&](unsigned i,std::uint16_t x,std::uint16_t y,std::uint8_t extent){
    // Lost lights produce out-of-range readings. Never clamp them into a screen corner.
    if(y>767)return;
    result.camera.dots[i]={static_cast<float>(x),static_cast<float>(y),1.f,true};
    result.extent[i]=extent;
  };
  const auto at=[](std::uint8_t lo,unsigned hi){
    return static_cast<std::uint16_t>(256u*(hi&3u)+lo);
  };
  if(extended){
    for(unsigned i=0;i<4;++i){
      const auto packed=ir[3*i+2];
      dot(i,at(ir[3*i],packed>>4),at(ir[3*i+1],packed>>6),packed&0xf);
    }
  } else {
    for(unsigned pair=0;pair<2;++pair){
      const auto u=ir.subspan(pair*5,5);
      dot(2*pair,at(u[0],u[2]>>4),at(u[1],u[2]>>6),0);
      dot(2*pair+1,at(u[3],u[2]),at(u[4],u[2]>>2),0);
    }
  }
  return result;
}
}

