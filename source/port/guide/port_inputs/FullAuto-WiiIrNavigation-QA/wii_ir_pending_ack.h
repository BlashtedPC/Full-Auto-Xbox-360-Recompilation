#pragma once
#include "wii_ir_camera_intent.h"

namespace full_auto::wii {
struct DriverCameraReply {
  SensorRoute device{};
  std::uint64_t observed_ms{},driver_frame{};
  std::uint8_t type{},request{},error{};
  bool exclusive{};
};
struct VerifiedCameraAck {
  SensorRoute device{};
  std::uint32_t generation{};
  CameraOp op{};
  bool success{};
};
// Operates only on reports already read by the one HID owner. No raw I/O
// and no ACK is claimed while stock communication owns the device.
// Once a flight times out on a live connection, do not reuse its ACK slot.
class WiiIrPendingAck {
 public:
  bool Arm(const CameraCommand& next,SensorRoute route,std::uint64_t before_frame,bool exclusive) noexcept {
    if(!exclusive||!before_frame||next.device!=route||flight_||
       (lost_.device==route.device&&route.generation<=lost_.generation))return false;
    const auto intent=WiiCameraControl(next);
    if(!intent)return false;
    flight_=Flight{next,*intent,before_frame};
    return true;
  }
  std::optional<VerifiedCameraAck> See(const DriverCameraReply& report) noexcept {
    if(!flight_||!report.exclusive||report.device!=flight_->cmd.device||
       !report.driver_frame||report.driver_frame<=flight_->after_frame||
       report.observed_ms<flight_->cmd.issued_ms||report.observed_ms-flight_->cmd.issued_ms>300)return {};
    const auto& f=*flight_;
    const bool mode_frame=f.intent.kind==WiiCameraIntent::Kind::InputFormat&&report.type==f.intent.value[0];
    if(!mode_frame&&(report.type!=0x22||report.request!=f.intent.report_id))return {};
    const VerifiedCameraAck out{report.device,f.cmd.sequence,f.cmd.op,mode_frame||!report.error};
    flight_.reset();
    return out;
  }
  // Expiration/mode conflict is fail-closed. The driver's stock reconciliation
  // can send its own rollback, but a delayed ACK cannot resurrect this route.
  bool Expire(SensorRoute route,std::uint64_t now,bool exclusively_still_owned) noexcept {
    if(!flight_||flight_->cmd.device!=route)return false;
    if(exclusively_still_owned&&now>=flight_->cmd.issued_ms&&now-flight_->cmd.issued_ms<=300)return false;
    lost_=route;
    flight_.reset();return true;
  }
  void Disconnected(SensorRoute route) noexcept{
    if(flight_&&flight_->cmd.device==route){lost_=route;flight_.reset();}
  }
  bool Pending()const noexcept{return flight_.has_value();}
 private:
  struct Flight {CameraCommand cmd;WiiCameraIntent intent;std::uint64_t after_frame;};
  SensorRoute lost_{};
  std::optional<Flight> flight_;
};
}
