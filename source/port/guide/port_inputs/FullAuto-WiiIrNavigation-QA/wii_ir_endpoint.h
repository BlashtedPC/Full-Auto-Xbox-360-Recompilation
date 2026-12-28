#pragma once
#include "full_auto_wii_ir_transport_wire.h"
#include "full_auto_wii_ir_active_report.h"
#include "wii_ir_pending_ack.h"
#include <mutex>

namespace full_auto::wii {
// The app must remove both SDL properties before destroying this endpoint.
// Do not hold this state lock while changing SDL properties. SDL callbacks
// carry a borrowed immutable registration and perform no SDL call or I/O.
class WiiIrEndpoint {
 public:
  WiiIrEndpoint()=default;
  WiiIrEndpoint(const WiiIrEndpoint&)=delete;
  WiiIrEndpoint& operator=(const WiiIrEndpoint&)=delete;
  const FullAutoWiiIrTransportV1* Transport()const noexcept{return &wire_;}
  const FullAutoWiiIrReportOwnerV1* ReportOwner()const noexcept{return &report_;}
  bool Select(SensorRoute scope,bool explicit_opt_in,bool owned_menu) {
    const std::lock_guard lock(m_);
    if(!scope.device||scope.device>UINT32_MAX||!scope.generation||!explicit_opt_in||!owned_menu||
       !cleanup_allowed_||route_.device||transition_.Get()!=State::idle)return false;
    route_=scope;enabled_=true;needs_detach_=false;return true;
  }
  void Retire(SensorRoute current) noexcept {
    const std::lock_guard lock(m_);
    if(current!=route_)return;
    enabled_=false;
    if(transition_.Get()==State::idle)ClearRoute();
    // Let an already queued command finish before starting rollback.
    // A timed-out command instead requires removing the properties.
  }
  bool Active(SensorRoute current)const noexcept{
    const std::lock_guard lock(m_);
    return current==route_&&enabled_&&!needs_detach_&&transition_.Get()==State::active;
  }
  bool NeedsDetach()const noexcept{
    const std::lock_guard lock(m_);
    return needs_detach_;
  }
  void Detached(SensorRoute current)noexcept {
    const std::lock_guard lock(m_);
    if(current!=route_&&route_.device)return;
    const bool expired=needs_detach_&&timed_out_;
    pending_.Disconnected(current);transition_.Disconnect(current);
    ClearRoute();needs_detach_=false;timed_out_=false;cleanup_allowed_=!expired;
  }
 private:
  using State=CameraTransition::State;
  static ExtensionKind Extension(Uint8 value)noexcept {
    if(value==FA_WII_IR_BARE)return ExtensionKind::none;
    if(value==FA_WII_IR_NUNCHUK)return ExtensionKind::nunchuk;
    return ExtensionKind::unsupported;
  }
  bool Next(Uint32 id,Uint64 now,Uint64 frame,Uint8 stock,Uint8 ext,FullAutoWiiIrRequest& out) {
    const std::lock_guard lock(m_);
    if(!now||!frame||id!=route_.device||!route_.generation||needs_detach_)return false;
    if(pending_.Pending()){
      if(pending_.Expire(route_,now,true)){timed_out_=needs_detach_=true;}
      return false;
    }
    const auto type=Extension(ext);
    const OwnedCamera current{route_,type,stock,enabled_,true,type!=ExtensionKind::unsupported};
    if(type==ExtensionKind::unsupported){needs_detach_=true;return false;}
    if(transition_.Get()==State::idle){
      if(!enabled_)return false;
      if(!transition_.Begin(current)){needs_detach_=true;return false;}
    }
    const auto command=transition_.Next(current,now);
    if(!command){
      if(transition_.Get()==State::failed)needs_detach_=true;
      return false;
    }
    const auto mapped=WiiCameraControl(*command);
    if(!mapped){needs_detach_=true;return false;}
    issued_=*command;after_frame_=frame;
    out={};out.sequence=command->sequence;out.register_address=mapped->register_address;
    switch(mapped->kind){
      case WiiCameraIntent::Kind::CameraFlag:out.kind=FA_WII_CAMERA_FLAG;break;
      case WiiCameraIntent::Kind::CameraRegister:out.kind=FA_WII_CAMERA_REGISTER;break;
      case WiiCameraIntent::Kind::InputFormat:out.kind=FA_WII_CAMERA_MODE;break;
    }
    out.report=mapped->report_id;out.count=mapped->count;
    for(unsigned j=0;j<mapped->count;++j)out.value[j]=mapped->value[j];
    return true;
  }
  void Queued(Uint32 id,Uint32 seq,bool ok) {
    const std::lock_guard lock(m_);
    if(id!=route_.device||!issued_||issued_->sequence!=seq)return;
    if(!ok)(void)transition_.Ack(route_,seq,issued_->op,false,issued_->issued_ms);
    else if(!pending_.Arm(*issued_,route_,after_frame_,true))needs_detach_=true;
    if(ok&&issued_->op==CameraOp::set_report){
      active_report_=issued_->enabled?issued_->value:0;
    }
    issued_.reset();
  }
  void Reply(Uint32 id,Uint64 now,Uint64 frame,const Uint8* packet,Uint8 size) {
    const std::lock_guard lock(m_);
    if(id!=route_.device||!packet||!size||needs_detach_)return;
    const auto type=packet[0];
    const bool ack=type==0x22&&size>=5;
    const bool match=FullAuto_WiiIrPacketSize(type)==size;
    if(!ack&&!match)return;
    const DriverCameraReply r{route_,now,frame,type,ack?packet[3]:Uint8(0),ack?packet[4]:Uint8(0),true};
    if(const auto observed=pending_.See(r))
      (void)transition_.Ack(route_,observed->generation,observed->op,observed->success,now);
    if(match&&type==active_report_)(void)transition_.Observe(route_,type,now);
    if(transition_.Get()==State::idle||transition_.Get()==State::failed){active_report_=0;needs_detach_=true;}
  }
  bool Expected(Uint32 id,Uint8& format,Uint8& phase)const {
    const std::lock_guard lock(m_);
    if(id!=route_.device||!enabled_||needs_detach_||!active_report_)return false;
    const auto at=transition_.Get();
    if(at==State::rollback||at==State::failed||at==State::idle)return false;
    format=active_report_;
    phase=at==State::active?FA_WII_IR_ACTIVE:FA_WII_IR_AWAITING_FRAME;
    return true;
  }
  void ClearRoute()noexcept{route_={};enabled_=false;issued_.reset();after_frame_=0;active_report_=0;}
  static bool SDLCALL NextThunk(void* self,Uint32 id,Uint64 now,Uint64 frame,Uint8 stock,Uint8 ext,FullAutoWiiIrRequest* out) {
    return self&&out&&static_cast<WiiIrEndpoint*>(self)->Next(id,now,frame,stock,ext,*out);
  }
  static void SDLCALL QueuedThunk(void* self,Uint32 id,Uint32 seq,bool ok){
    if(self)static_cast<WiiIrEndpoint*>(self)->Queued(id,seq,ok);
  }
  static void SDLCALL ReplyThunk(void* self,Uint32 id,Uint64 now,Uint64 frame,const Uint8* r,Uint8 size){
    if(self)static_cast<WiiIrEndpoint*>(self)->Reply(id,now,frame,r,size);
  }
  static bool SDLCALL ExpectedThunk(void* self,Uint32 id,Uint8* format,Uint8* phase){
    return self&&format&&phase&&static_cast<const WiiIrEndpoint*>(self)->Expected(id,*format,*phase);
  }
  mutable std::mutex m_;
  CameraTransition transition_;
  WiiIrPendingAck pending_;
  SensorRoute route_{};
  std::optional<CameraCommand> issued_;
  std::uint64_t after_frame_{};
  Uint8 active_report_{};
  bool enabled_{},needs_detach_{},timed_out_{},cleanup_allowed_{true};
  FullAutoWiiIrTransportV1 wire_{FULL_AUTO_WII_IR_TRANSPORT_ABI,sizeof(wire_),this,&NextThunk,&QueuedThunk,&ReplyThunk};
  FullAutoWiiIrReportOwnerV1 report_{FULL_AUTO_WII_IR_REPORT_ABI,sizeof(report_),this,&ExpectedThunk};
};
}
