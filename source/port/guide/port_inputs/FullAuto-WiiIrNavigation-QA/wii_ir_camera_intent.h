#pragma once
#include "wii_ir_mode.h"

namespace full_auto::wii {
// Declarative camera controls only, based on the published IR setup sequence.
// Real transport ownership, device ACK routing, rollback, and stock report
// reconciliation must be provided by the owning SDL driver.
struct WiiCameraIntent {
  enum class Kind { CameraFlag, CameraRegister, InputFormat };
  Kind kind;
  std::uint8_t report_id{};
  std::uint32_t register_address{};
  std::array<std::uint8_t,9> value{};
  std::uint8_t count{};
};
inline std::optional<WiiCameraIntent> WiiCameraControl(const CameraCommand& step) noexcept {
  using Kind=WiiCameraIntent::Kind;
  if(!step.device.device||!step.device.generation||!step.sequence||!step.issued_ms)return {};
  const auto flag=[&](std::uint8_t id){
    return WiiCameraIntent{Kind::CameraFlag,id,0,{static_cast<std::uint8_t>(step.enabled?0x06:0x02)},1};
  };
  const auto reg=[](std::uint32_t addr,std::array<std::uint8_t,9> bytes,std::uint8_t count){
    return WiiCameraIntent{Kind::CameraRegister,0x16,addr,bytes,count};
  };
  if(step.op!=CameraOp::format&&step.op!=CameraOp::set_report&&step.value)return {};
  switch(step.op){
    case CameraOp::pixel_clock:return flag(0x13);
    case CameraOp::camera_logic:return flag(0x1a);
    case CameraOp::hold:if(step.enabled)return reg(0xb00030,{0x01},1);break;
    case CameraOp::sensitivity_a:if(step.enabled)return reg(0xb00000,{0x02,0x00,0x00,0x71,0x01,0x00,0xaa,0x00,0x64},9);break;
    case CameraOp::sensitivity_b:if(step.enabled)return reg(0xb0001a,{0x63,0x03},2);break;
    case CameraOp::format:if(step.enabled&&(step.value==1||step.value==3))return reg(0xb00033,{step.value},1);break;
    case CameraOp::start:if(step.enabled)return reg(0xb00030,{0x08},1);break;
    case CameraOp::set_report:
      if(step.enabled?(step.value==0x33||step.value==0x37):
                     (step.value==0x30||step.value==0x31||step.value==0x32||step.value==0x34||step.value==0x35))
        return WiiCameraIntent{Kind::InputFormat,0x12,0,{step.value},1};
      break;
  }
  return {};
}
}
