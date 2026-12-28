#pragma once
#include "wii_ir_report.h"
#include "wii_menu_route.h"

namespace full_auto::wii {
// Reporting and input consumption are separate. Caller consumes native A
// only for the same authorized Wii owner while this exact Guide/menu takes
// its IR action; unrelated controllers and actual mouse input remain stock.
struct IrGuideResult {
  MenuActions action;
  bool claim_remote_a{},claim_remote_home{};
};
struct IrMenuFrame {
  ScopeKind scope{};
  std::uint64_t scene{},now{};
  bool focus{},enabled{},calibrating{},competing_pointer{};
  float thumb_x{},thumb_y{};
};
class WiiIrGuideAdapter {
 public:
  void Bind(SensorRoute chosen) {
    route_=chosen;point_.Attach(chosen);menu_.Bind(chosen);epoch_=0;prior_scope_=ScopeKind::none;armed_=false;
  }
  IrGuideResult Tick(const IrMenuFrame& f,const MotionIrReport& report,const IrCalibration* cal) {
    IrGuideResult out;
    const bool capable=f.scope==ScopeKind::guide||f.scope==ScopeKind::menu;
    if(!capable||!f.focus||!f.enabled||f.calibrating||f.competing_pointer||!f.scene||
       report.camera.route!=route_||!route_.device||!route_.generation||
       !report.camera.sample_ms||report.camera.sample_ms>f.now||f.now-report.camera.sample_ms>85){
      menu_.LoseFocus();prior_scope_=ScopeKind::none;epoch_=0;armed_=false;return out;
    }
    if(f.scene!=epoch_||f.scope!=prior_scope_){menu_.LoseFocus();armed_=false;}
    epoch_=f.scene;prior_scope_=f.scope;
    const auto hover=cal?point_.Frame(*cal,report.camera,f.now,true,true,false):std::nullopt;
    const auto& b=report.buttons;
    if(!armed_){
      if(b.a||b.home||b.left||b.right||b.up||b.down||!std::isfinite(f.thumb_x)||
         !std::isfinite(f.thumb_y)||std::abs(f.thumb_x)>=.58f||std::abs(f.thumb_y)>=.58f)return out;
      armed_=true;
    }
    out.action=menu_.Update({route_,f.scope,f.scene,report.camera.sample_ms,true,true,false,
           b.a,b.home,b.left,b.right,b.up,b.down,f.thumb_x,f.thumb_y,hover},f.now);
    out.claim_remote_a=true;
    out.claim_remote_home=true;
    return out;
  }
 private:
  SensorRoute route_{};
  std::uint64_t epoch_{};
  ScopeKind prior_scope_{ScopeKind::none};
  bool armed_{};
  IrNavigation point_;
  WiiMenuRouter menu_;
};
}
