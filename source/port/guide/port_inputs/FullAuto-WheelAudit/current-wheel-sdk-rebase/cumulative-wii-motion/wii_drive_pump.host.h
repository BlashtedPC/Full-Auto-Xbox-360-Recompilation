#pragma once
#include "attested_wii_steering.host.h"
#include "wii_mode_owner.host.h"
#include "wii_steering_handoff.host.h"

namespace full_auto::sdl_origin {
struct WiiDriveFrame {
  std::uint64_t title{},race{},profile{};
  bool local_offline_solo{},focused{},paused{},guide_open{},tilt_enabled{},stock_axis{};
};
// Until a verified stable physical identity has a local persistence codec,
// calibration is a single exact connection/profile decision, not a reusable default.
struct WiiDriveCalibration {
  std::uint64_t title{},profile{},pad{},connection{};
  std::uint32_t instance{};
  full_auto::wii::TiltCalibration geometry;
};
template<class Owner>
class WiiDrivePump {
 public:
  WiiDrivePump(WiiModeOwner<Owner>& mode,WiiSteeringHandoff& sample):mode_(mode),sample_(sample){}
  WiiDrivePump(const WiiDrivePump&)=delete;
  WiiDrivePump& operator=(const WiiDrivePump&)=delete;
  std::optional<WiiRaceAuthority> Tick(const WiiDriveFrame& frame,
      const std::optional<WiiOwnerObservation>& seen,
      const std::optional<WiiDriveCalibration>& cal,std::uint64_t now) {
    if(!frame.title||!frame.race||!frame.profile||!frame.local_offline_solo||
       !frame.focused||frame.paused||frame.guide_open||!frame.tilt_enabled||frame.stock_axis||
       !seen||!cal||cal->title!=frame.title||cal->profile!=frame.profile||
       cal->pad!=seen->pad||cal->connection!=seen->connection||cal->instance!=seen->instance||
       !full_auto::wii::ValidTiltCalibration(cal->geometry)){StopDrive();return {};}
    WiiRaceAuthority scope{frame.title,frame.race,frame.profile,1,seen->topology,
       seen->source_revision,seen->source,true,true,true};
    const auto want=ScopedWiiMotionGrant(scope,*seen,now);
    if(!want||mode_.Use()==WiiUse::Calibration){StopDrive();return {};}
    if(bound_&&(seen->topology!=topology_||seen->source_revision!=source_revision_||seen->source!=source_))StopDrive();
    const WiiUseRequest request{*want,frame.profile,frame.race,true,false,false,true,true};
    if(!mode_.Change(request)){StopDrive();return {};}
    const auto grant=mode_.Grant();
    scope.revision=grant.revision;
    if(grant!=bound_) {
      (void)sample_.Clear();
      if(!steer_.Bind(grant,frame.profile,now,cal->geometry)){StopDrive();return {};}
      bound_=grant;topology_=seen->topology;source_revision_=seen->source_revision;source_=seen->source;
    }
    const auto next=mode_.Read(WiiUse::Drive,now);
    if(!next){(void)sample_.Clear();return scope;}
    if(const auto a=steer_.Consume(*next,grant,frame.profile,now,true,false))
      (void)sample_.Publish(scope,*seen,*a,next->capture_ms,now);
    return scope;
  }
  void StopDrive() noexcept {
    if(mode_.Use()==WiiUse::Drive)mode_.Off();
    bound_={};topology_=source_revision_=0;source_=0;
    (void)sample_.Clear();
  }
 private:
  WiiModeOwner<Owner>& mode_;
  WiiSteeringHandoff& sample_;
  MotionGrant bound_{};
  std::uint64_t topology_{},source_revision_{};
  std::uint32_t source_{};
  AttestedWiiSteering steer_;
};
}
