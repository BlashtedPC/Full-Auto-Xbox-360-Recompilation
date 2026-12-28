#pragma once
#include "wii_drive_pump.host.h"
#include "wii_native_axis_edit.host.h"
#include "wii_tilt_setup.host.h"

namespace full_auto::sdl_origin {
// Owner thread manages policy/transport. SDK pre-merge sees only borrowed
// descriptor validation and bounded atomic snapshots, not settings or SDL.
template<class Transport>
class WiiTitleRuntime {
 public:
  explicit WiiTitleRuntime(Transport& transport):owner_(transport),mode_(owner_),drive_(mode_,axes_){}
  WiiTitleRuntime(const WiiTitleRuntime&)=delete;
  WiiTitleRuntime& operator=(const WiiTitleRuntime&)=delete;
  bool InstallCalibration(const WiiDriveCalibration& selected,bool explicit_confirm) {
    if(!explicit_confirm||!selected.title||!selected.profile||!selected.pad||!selected.connection||
       !selected.instance||!full_auto::wii::ValidTiltCalibration(selected.geometry))return false;
    Stop();
    calibration_=selected;
    return true;
  }
  bool BeginSetup(std::uint64_t title,std::uint64_t profile,const OriginV1& selected,
                  bool focused,bool guide_visible,bool explicit_select) {
    if(!explicit_select||!SetupOrigin(selected)||!title||!profile||!focused||!guide_visible)return false;
    CancelSetup();
    Stop();
    const WiiUseRequest request{{selected.pad,selected.connection,title,0,selected.instance},
        profile,0,true,true,true,false,false};
    if(!mode_.Change(request))return false;
    setup_request_=request;
    setup_.emplace(mode_.Grant());
    return true;
  }
  std::optional<WiiTiltSetup::Step> SetupStep()const noexcept{
    return setup_?std::optional{setup_->Next()}:std::nullopt;
  }
  bool KeepSetup(std::uint64_t title,std::uint64_t profile,const std::optional<OriginV1>& latest,
                 bool focused,bool guide_visible) noexcept{
    if(!setup_)return false;
    if(!focused||!guide_visible||!latest||!SetupOrigin(*latest)||
       setup_request_.device.session!=title||setup_request_.player!=profile||
       setup_request_.device.pad!=latest->pad||setup_request_.device.instance!=latest->instance||
       setup_request_.device.connection!=latest->connection||
       !mode_.Change(setup_request_)){CancelSetup();return false;}
    return true;
  }
  bool CaptureSetup(std::uint64_t now) {
    const auto input=mode_.Read(WiiUse::Calibration,now);
    return setup_&&input&&setup_->Capture(*input,now);
  }
  bool ConfirmSetup() {
    if(!setup_||!setup_->Finish()||mode_.Use()!=WiiUse::Calibration)return false;
    const auto g=mode_.Grant();
    const WiiDriveCalibration result{g.session,setup_request_.player,g.pad,g.connection,g.instance,*setup_->Finish()};
    CancelSetup();
    return InstallCalibration(result,true);
  }
  void CancelSetup() noexcept {
    setup_.reset();setup_request_={};
    if(mode_.Use()==WiiUse::Calibration)mode_.Off();
  }
  const std::optional<WiiDriveCalibration>& Calibration()const noexcept{return calibration_;}
  void Reset() noexcept {CancelSetup();Stop();calibration_.reset();}
  void Tick(const WiiDriveFrame& frame,const std::optional<WiiOwnerObservation>& seen,
            std::uint64_t now) {
    if(setup_&&(!frame.focused||!frame.guide_open||frame.title!=setup_request_.device.session||
       frame.profile!=setup_request_.player))CancelSetup();
    const auto prior=Snapshot();
    if(!seen||!prior||prior->title!=frame.title||prior->run!=frame.race||
       prior->profile!=frame.profile||prior->topology!=seen->topology||
       prior->source_revision!=seen->source_revision||prior->source!=seen->source||
       !frame.local_offline_solo||!frame.focused||frame.paused||frame.guide_open||
       !frame.tilt_enabled||frame.stock_axis)Write({});
    const auto next=drive_.Tick(frame,seen,calibration_,now);
    if(next)Write({next->title,next->run,next->profile,next->revision,next->topology,
                   next->source_revision,next->source});
    else Write({});
  }
  std::optional<full_auto::input_owner::wire::NativeEditsV1> Premerge(
      const full_auto::input_owner::wire::NativeReadV2& read,const OriginV1& exact,
      std::uint64_t live_title,std::uint64_t now)const noexcept {
    const auto before=epoch_.load();
    const auto scope=Snapshot();
    if(!scope||scope->title!=live_title)return {};
    const auto edit=NativeWiiAxisEdit(read,exact,*scope,axes_,now);
    if(!edit||epoch_.load()!=before)return {};
    return edit;
  }
 private:
  using ScalarScope=std::array<std::uint64_t,7>;
  static bool SetupOrigin(const OriginV1& d)noexcept{
    return d.bytes==sizeof(d)&&d.version==kSchema&&d.pad&&d.connection&&d.instance&&
        d.vendor==0x057e&&(d.product==0x0306||d.product==0x0330)&&
        (d.capabilities&(Motion|kWiiScopeMask|HasVirtualTransport))==(Motion|WiiBare);
  }
  void Write(const ScalarScope& data)noexcept{
    const auto prior=epoch_.load();
    if(prior>UINT64_MAX-2)return;
    epoch_.store(prior+1);
    for(std::size_t i=0;i<data.size();++i)scope_[i].store(data[i]);
    epoch_.store(prior+2);
  }
  std::optional<WiiRaceAuthority> Snapshot()const noexcept {
    const auto before=epoch_.load();
    if(!before||(before&1))return {};
    ScalarScope v{};
    for(std::size_t i=0;i<v.size();++i)v[i]=scope_[i].load();
    if(epoch_.load()!=before||!v[0])return {};
    return WiiRaceAuthority{v[0],v[1],v[2],v[3],v[4],v[5],static_cast<std::uint32_t>(v[6]),true,true,true};
  }
  void Stop()noexcept{Write({});drive_.StopDrive();mode_.Off();}
  WiiMotionOwner<Transport> owner_;
  WiiModeOwner<WiiMotionOwner<Transport>> mode_;
  WiiSteeringHandoff axes_;
  WiiDrivePump<WiiMotionOwner<Transport>> drive_;
  std::optional<WiiDriveCalibration> calibration_;
  std::optional<WiiTiltSetup> setup_;
  WiiUseRequest setup_request_{};
  std::array<std::atomic<std::uint64_t>,7> scope_{};
  std::atomic<std::uint64_t> epoch_{};
};
}
