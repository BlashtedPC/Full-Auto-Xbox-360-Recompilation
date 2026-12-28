#pragma once
#include "pause_stock_draw.h"
#include <optional>
#include <utility>

namespace full_auto::menu {
struct SelectedResume { PauseDrawKey key; PauseRect bounds; uint64_t sampled; };
struct ResumePoint { float x,y; };
class ResumeGesture {
  struct Press { SelectedResume scope; ResumePoint point; uint64_t at; };
  struct Confirm { SelectedResume scope; ResumePoint point; uint64_t at; };
  bool captured_=false;
  std::optional<Press> press_;
  std::optional<Confirm> pending_;
  static bool Fresh(uint64_t now,uint64_t time,uint64_t max) {
    return time && now>=time && now-time<=max;
  }
  static bool Active(const std::optional<SelectedResume>& s,uint64_t now) {
    return s&&Fresh(now,s->sampled,75)&&PauseDraw::Valid(s->bounds);
  }
  static bool Inside(PauseRect r,ResumePoint p) {
    constexpr float inset=.003f;
    return p.x>r.left+inset&&p.x<r.right-inset&&p.y>r.top+inset&&p.y<r.bottom-inset;
  }
  static bool Same(const SelectedResume& a,const SelectedResume& b) {
    return a.key==b.key&&std::abs(a.bounds.left-b.bounds.left)<.002f&&
           std::abs(a.bounds.right-b.bounds.right)<.002f&&
           std::abs(a.bounds.top-b.bounds.top)<.002f&&std::abs(a.bounds.bottom-b.bounds.bottom)<.002f;
  }
 public:
  void Cancel() { press_.reset(); pending_.reset(); }
  void Reset() { Cancel(); captured_=false; }
  bool Captured() const {return captured_;}
  bool Down(const std::optional<SelectedResume>& s,uint64_t now,std::optional<ResumePoint> p) {
    if(captured_)return true;
    if(!p||!Active(s,now))return false;
    captured_=true;press_.reset();
    if(Inside(s->bounds,*p)&&!pending_)press_=Press{*s,*p,now};
    return true; // blank clicks must not become a stock confirm.
  }
  void Move(std::optional<ResumePoint> p) {
    if(!press_)return;
    if(!p){press_.reset();return;}
    const auto dx=(p->x-press_->point.x)*16.f/9.f,dy=p->y-press_->point.y;
    if(!(dx*dx+dy*dy<=.012f*.012f)) press_.reset();
  }
  bool Up(const std::optional<SelectedResume>& s,uint64_t now,std::optional<ResumePoint> p) {
    if(!std::exchange(captured_,false))return false;
    Move(p);
    if(p&&press_&&Active(s,now)&&!pending_&&Fresh(now,press_->at,350)&&Same(*s,press_->scope)&&
       Inside(s->bounds,*p)&&Inside(press_->scope.bounds,*p))
      pending_=Confirm{*s,*p,now};
    press_.reset();
    return true;
  }
  bool ConfirmOnPoll(const std::optional<SelectedResume>& s,uint64_t now) {
    if(!Active(s,now)){Cancel();return false;}
    if(press_&&!Same(*s,press_->scope))press_.reset();
    const auto ready=std::exchange(pending_,{});
    return ready&&Fresh(now,ready->at,120)&&Same(*s,ready->scope)&&Inside(s->bounds,ready->point);
  }
};
}
