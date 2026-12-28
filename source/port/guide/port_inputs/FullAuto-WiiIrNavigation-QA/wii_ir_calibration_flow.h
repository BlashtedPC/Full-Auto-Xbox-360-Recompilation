#pragma once
#include "wii_ir_calibration.h"
#include "wii_ir_guide_adapter.h"

namespace full_auto::wii {
struct WiiIrTarget {float x{},y{};const char* instruction;};
struct WiiViewport {float x{},y{},width{},height{};};
struct WiiScreenPointer {float x{},y{},angle{};};
inline std::optional<WiiScreenPointer> ProjectWiiPointer(IrPointer p,WiiViewport v) noexcept {
  if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.width)||!std::isfinite(v.height)||
     v.width<320||v.height<240||!std::isfinite(p.x)||!std::isfinite(p.y)||
     !std::isfinite(p.tilt_degrees)||p.x<0||p.x>1||p.y<0||p.y>1||std::abs(p.tilt_degrees)>50)return {};
  // The rim used in calibration and presentation is identical.
  constexpr float inset=16.f;
  return WiiScreenPointer{v.x+inset+p.x*(v.width-2*inset),
    v.y+inset+p.y*(v.height-2*inset),p.tilt_degrees};
}
class WiiIrCalibrationFlow {
 public:
  enum class Status { Unknown, Aiming, Ready, Calibrated, Failed };
  bool Begin(SensorRoute route,std::uint64_t owner,std::uint64_t title,bool explicit_opt_in,bool foreground){
    if(!route.device||!route.generation||!owner||!title||!explicit_opt_in||!foreground)return false;
    setup_.Start(route);
    current_=route;owner_=owner;title_=title;result_.reset();ready_=false;collecting_=true;
    return true;
  }
  std::optional<WiiIrTarget> Target(WiiViewport v)const noexcept{
    if(!collecting_)return {};
    constexpr std::array points{IrPointer{0,.5f,0},IrPointer{1,.5f,0},IrPointer{.5f,0,0},IrPointer{.5f,1,0}};
    constexpr std::array<const char*,4> text{"Aim at the left marker","Aim at the right marker",
      "Aim at the top marker","Aim at the bottom marker"};
    const auto i=setup_.Target();
    if(i>=points.size())return {};
    const auto position=ProjectWiiPointer(points[i],v);
    if(!position)return {};
    return WiiIrTarget{position->x,position->y,text[i]};
  }
  Status Frame(SensorRoute route,std::uint64_t owner,std::uint64_t title,const MotionIrReport* sample,
               std::uint64_t now,bool foreground) {
    if(!foreground||route!=current_||owner!=owner_||title!=title_){Cancel();return Status::Unknown;}
    if(!collecting_)return result_?Status::Calibrated:Status::Unknown;
    if(!sample){ready_=false;return Status::Aiming;}
    ready_=setup_.Collect(sample->camera,now,true);
    return ready_?Status::Ready:Status::Aiming;
  }
  Status Confirm(SensorRoute route,std::uint64_t owner,std::uint64_t title,std::uint64_t now,bool foreground){
    if(!foreground||route!=current_||owner!=owner_||title!=title_){Cancel();return Status::Unknown;}
    if(!collecting_||!ready_||!setup_.Confirm(now))return Status::Aiming;
    ready_=false;
    if(setup_.Target()!=4)return Status::Aiming;
    result_=setup_.Completed();collecting_=false;
    return result_?Status::Calibrated:Status::Failed;
  }
  const std::optional<IrCalibration>& Result() const noexcept{return result_;}
  void Cancel()noexcept{
    current_={};owner_=title_=0;ready_=collecting_=false;result_.reset();
  }
 private:
  CalibrationSession setup_;
  std::optional<IrCalibration> result_;
  SensorRoute current_{};
  std::uint64_t owner_{},title_{};
  bool ready_{},collecting_{};
};
}
