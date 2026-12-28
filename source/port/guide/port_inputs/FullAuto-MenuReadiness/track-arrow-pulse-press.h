#pragma once
#include "car-footer-scope/car-footer-pick.h"
namespace full_auto::menu {
// Press-only hint for stock scroll arrows that stop submitting geometry
// during the dark end of their repeating pulse. It is never a release witness.
class TrackArrowPulsePress {
  struct Sample { CarFooterShape shape; float alpha{}; };
  std::array<std::optional<Sample>,2> last_{};
  CarFooterScope scope_{};
 public:
  void PublishScope(CarFooterScope s) {
    if(s!=scope_) { scope_=s; last_={}; }
  }
  void Observe(CarFooterIntent side,const CarFooterShape& f,float alpha) {
    const auto i=static_cast<unsigned>(side);
    if(i>=last_.size()||f.scope!=scope_)return;
    if(last_[i]&&last_[i]->shape.seen_ms>f.seen_ms)return;
    last_[i]=Sample{f,alpha};
  }
  std::optional<CarFooterTarget> PressHint(CarFooterScope scope,uint64_t now,float x,float y) const {
    if(scope!=scope_||!scope.receiver||!scope.root||!scope.ui_thread||!scope.generation)return {};
    std::optional<CarFooterTarget> r;
    for(unsigned i=0;i<last_.size();++i) {
      if(!last_[i])continue;
      const auto& a=*last_[i]; const auto& f=a.shape; const auto& b=f.rect;
      if(!f.seen_ms||now<f.seen_ms||now-f.seen_ms<=80||now-f.seen_ms>140||
         !(a.alpha>=1.f/255.f&&a.alpha<=.06f)||!f.stock_enabled||!f.stock_focus_owned||
         f.modal||!f.sender||!f.element||!(b[0]>=0&&b[2]<=1&&b[1]>=0&&b[3]<=1)||
         !(x>=b[0]&&x<b[2]&&y>=b[1]&&y<b[3]))continue;
      if(r)return {};
      r=CarFooterTarget{static_cast<CarFooterIntent>(i),scope,f.sender,f.element};
    }
    return r;
  }
};
}

