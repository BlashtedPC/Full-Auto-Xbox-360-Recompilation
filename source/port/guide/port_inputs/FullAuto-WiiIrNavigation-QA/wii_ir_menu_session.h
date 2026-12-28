#pragma once
#include "sdl_wii_ir_lease.h"
#include "wii_ir_guide_adapter.h"

namespace full_auto::wii {
// Owner-thread coordinator only. The caller supplies the attested explicit
// selection, actual title scene, SDL monotonic time, and a calibration bound
// to the current device/profile. This layer never lists or picks a device.
template <typename Lease = SdlWiiIrLease>
class WiiIrMenuSession {
 public:
  IrGuideResult Tick(const IrMenuFrame& f,const SdlWiiIrSelection* chosen,
                     const IrCalibration* cal) {
    const bool menu=f.scope==ScopeKind::guide||f.scope==ScopeKind::menu;
    const bool allowed=menu&&f.focus&&f.enabled&&f.scene&&f.now&&!f.competing_pointer&&
                       chosen&&chosen->attested_bare_or_nunchuk&&
                       chosen->instance&&chosen->route.device==chosen->instance&&
                       chosen->route.generation;
    const auto target=allowed?chosen->route:SensorRoute{};
    const bool changed=target!=wanted_;
    if(changed) {
      wanted_=target;
      attempted_=false;
      sample_.reset(); hover_.reset();
      adapter_.Bind(target);
    }
    if(changed||scene_!=f.scene||scope_!=f.scope||calibrating_!=f.calibrating) {
      scene_=f.scene;
      scope_=f.scope;
      calibrating_=f.calibrating;
      sample_.reset(); hover_.reset();
      boundary_=f.now;
      adapter_.Bind(target);
    }
    // A normal focus/menu loss requests a rollback on the selected live
    // device. A changed, disconnected or unsupported device never receives
    // commands meant for the old connection.
    lease_.Tick(chosen,f.focus,allowed,f.now);
    if(!allowed)return {};
    if(!lease_.Opened()&&!attempted_) {
      attempted_=true;
      (void)lease_.Open(*chosen,true,true,f.now);
    }
    if(!lease_.Opened()) {
      sample_.reset(); hover_.reset();
      return {};
    }
    bool advanced=false;
    if(const auto fresh=lease_.Take(target);
       fresh&&fresh->camera.route==target&&fresh->camera.sample_ms>boundary_&&
       fresh->camera.sample_ms<=f.now&&
       (!sample_||fresh->camera.sample_ms>sample_->camera.sample_ms)) {sample_=*fresh;advanced=true;}
    if(!sample_||f.now<sample_->camera.sample_ms||f.now-sample_->camera.sample_ms>85) {
      sample_.reset(); hover_.reset();
      adapter_.Bind(target);
      return {};
    }
    if(f.calibrating)return {};
    auto out=adapter_.Tick(f,*sample_,cal);
    if(advanced)hover_=out.action.hover;
    else if(out.claim_remote_a&&cal&&cal->configured_device==target.device)out.action.hover=hover_;
    return out;
  }

  std::optional<MotionIrReport> CalibrationSample()const {
    return calibrating_?sample_:std::nullopt;
  }

 private:
  Lease lease_;
  WiiIrGuideAdapter adapter_;
  SensorRoute wanted_{};
  ScopeKind scope_{ScopeKind::none};
  std::optional<MotionIrReport> sample_;
  std::optional<IrPointer> hover_;
  std::uint64_t scene_{},boundary_{};
  bool attempted_{},calibrating_{};
};
}