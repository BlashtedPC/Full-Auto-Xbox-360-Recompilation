#pragma once
#include "wii_ir_navigation.h"
#include <array>
#include <cstdint>
#include <optional>

namespace full_auto::wii {
enum class ExtensionKind : std::uint8_t { none, nunchuk, unsupported };
enum class CameraOp : std::uint8_t { pixel_clock, camera_logic, hold, sensitivity_a,
                                     sensitivity_b, format, start, set_report };
struct CameraCommand {
  SensorRoute device{};
  CameraOp op{};
  bool enabled{};
  std::uint8_t value{};
  std::uint32_t sequence{};
  std::uint64_t issued_ms{};
};
struct OwnedCamera {
  SensorRoute device{};
  ExtensionKind extension{};
  std::uint8_t stock_report{};
  bool policy_allows{}, real_wii{}, exclusive_command_slot{};
};
// Sequencing over an existing authorized device/command owner; it does not send raw packets.
// The transport must tag only its current acknowledged command, not infer sequence from report id.
class CameraTransition {
 public:
  enum class State { idle, configure, need_report, active, rollback, failed };
  bool Begin(OwnedCamera d) {
    if(state_!=State::idle||!d.policy_allows||!d.real_wii||!d.exclusive_command_slot||
       !d.device.device||!d.device.generation||(d.extension!=ExtensionKind::none&&d.extension!=ExtensionKind::nunchuk)||
       (d.extension==ExtensionKind::none&&d.stock_report!=0x30&&d.stock_report!=0x31&&d.stock_report!=0x35)||
       (d.extension==ExtensionKind::nunchuk&&d.stock_report!=0x32&&d.stock_report!=0x35))return false;
    owner_=d;
    desired_=d.extension==ExtensionKind::none?0x33:0x37;
    state_=State::configure;ix_=0;
    return true;
  }
  std::optional<CameraCommand> Next(OwnedCamera live,std::uint64_t now){
    if(!now||live.device!=owner_.device||!live.exclusive_command_slot)return {};
    if(state_==State::idle||state_==State::failed)return {};
    if(state_!=State::rollback&&(!live.policy_allows||!live.real_wii||live.extension!=owner_.extension||
          live.stock_report!=owner_.stock_report)) {
      // Use newly verified stock mode if the extension changed during the transition.
      // Stop sending until the current driver confirms a usable replacement.
      if(!StockMode(live.stock_report)){Disconnect(live.device);return {};}
      owner_.stock_report=live.stock_report;
      Stop();
    }
    if(in_flight_&&now<in_flight_->issued_ms)return {};
    if(in_flight_&&now-in_flight_->issued_ms>300){
      if(state_==State::rollback){state_=State::failed;in_flight_.reset();return {};}
      Stop();
    }
    if(in_flight_)return {};
    if(state_==State::need_report){
      if(now>=await_started_&&now-await_started_>450)Stop();
      else return {};
    }
    if(state_==State::active)return {};
    auto cmd=state_==State::configure?Config(ix_):Restore(ix_);
    if(!cmd||next_==UINT32_MAX){state_=State::failed;return {};}
    in_flight_=CameraCommand{owner_.device,cmd->op,cmd->enabled,cmd->value,++next_,now};
    return in_flight_;
  }
  bool Ack(SensorRoute d,std::uint32_t seq,CameraOp op,bool ok,std::uint64_t now){
    if(!in_flight_||d!=owner_.device||seq!=in_flight_->sequence||op!=in_flight_->op||
       now<in_flight_->issued_ms||now-in_flight_->issued_ms>300)return false;
    in_flight_.reset();
    if(!ok&&state_==State::configure){Stop();return true;}
    if(!ok&&state_==State::rollback){
      rollback_error_=true; // still attempt both disable commands plus the stock report restoration
    }
    ++ix_;
    if(state_==State::configure&&ix_==8){state_=State::need_report;await_started_=now;}
    if(state_==State::rollback&&ix_==3){state_=rollback_error_?State::failed:State::idle;owner_={};}
    return true;
  }
  bool Observe(SensorRoute d,std::uint8_t report,std::uint64_t now){
    if(state_!=State::need_report||d!=owner_.device||report!=desired_||
       now<await_started_||now-await_started_>450)return false;
    state_=State::active;
    return true;
  }
  void Stop(){
    if(state_==State::idle||state_==State::failed||state_==State::rollback)return;
    // The owning transport must drain/cancel its outstanding report before supplying an exclusive slot again.
    state_=State::rollback;in_flight_.reset();ix_=0;rollback_error_=false;
  }
  void Disconnect(SensorRoute route){
    if(route!=owner_.device)return;
    owner_={};ix_=0;state_=State::idle;in_flight_.reset();
  }
  State Get() const{return state_;}
 private:
  struct Op{CameraOp op;bool enabled;std::uint8_t value;};
  static bool StockMode(std::uint8_t report){return report>=0x30&&report<=0x35&&report!=0x33;}
  std::optional<Op> Config(unsigned i) const {
    const std::array q{Op{CameraOp::pixel_clock,true,0},Op{CameraOp::camera_logic,true,0},
      Op{CameraOp::hold,true,0},Op{CameraOp::sensitivity_a,true,0},Op{CameraOp::sensitivity_b,true,0},
      Op{CameraOp::format,true,static_cast<std::uint8_t>(desired_==0x33?3:1)},Op{CameraOp::start,true,0},
      Op{CameraOp::set_report,true,desired_}};
    if(i>=q.size())return {};
    return q[i];
  }
  std::optional<Op> Restore(unsigned i) const {
    const std::array q{Op{CameraOp::camera_logic,false,0},Op{CameraOp::pixel_clock,false,0},
      Op{CameraOp::set_report,false,owner_.stock_report}};
    if(i>=q.size())return {};
    return q[i];
  }
  OwnedCamera owner_{};
  State state_{State::idle};
  std::uint8_t desired_{};
  unsigned ix_{};
  std::uint32_t next_{};
  std::uint64_t await_started_{};
  bool rollback_error_{};
  std::optional<CameraCommand> in_flight_;
};
}

