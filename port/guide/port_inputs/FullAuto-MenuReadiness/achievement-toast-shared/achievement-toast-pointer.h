#pragma once
#include "achievement-toast-action.h"
#include <cmath>
#include <mutex>

namespace recomp::guide {
struct ToastRect {
  float x0{},y0{},x1{},y1{};
  bool WithinNormalizedViewport() const {
    return x0>=0&&y0>=0&&x1<=1&&y1<=1&&x0<x1&&y0<y1;
  }
  bool Contains(float x,float y) const {
    return x>=x0&&x<x1&&y>=y0&&y<y1;
  }
};
class AchievementToastPointer {
  std::mutex mutex_;
  AchievementToastAction action_;
  std::optional<UnlockToast> visible_;
  std::optional<AchievementTarget> request_;
  ToastRect bounds_;
  float start_x_{},start_y_{};
  bool captured_{};
  std::uint64_t last_instance_{};
 public:
  // One publisher, the UI frame that painted the toast. Time is monotonic and
  // bounds are normalized in the same client viewport as the input events.
  bool Publish(UnlockToast toast,ToastRect bounds) {
    std::lock_guard lock(mutex_);
    if(!bounds.WithinNormalizedViewport()||!toast.instance||toast.instance<last_instance_||
       (toast.instance==last_instance_&&(!visible_||*visible_!=toast)))return false;
    if(!visible_||*visible_!=toast)request_.reset();
    last_instance_=toast.instance;
    visible_=toast;
    bounds_=bounds;
    action_.Present(toast);
    return true;
  }
  void Withdraw() {
    std::lock_guard lock(mutex_);
    action_.Present({});
    visible_.reset();
    request_.reset();
  }
  // Focus loss invalidates the activation but the matching release is still ours.
  void CancelGesture() {
    std::lock_guard lock(mutex_);
    action_.CancelPointer();
    request_.reset();
  }
  bool Down(std::uint64_t now,float x,float y,bool blocked) {
    std::lock_guard lock(mutex_);
    if(captured_)return true;
    if(!visible_||!action_.PointerDown(now,visible_->target,bounds_.Contains(x,y),blocked))return false;
    start_x_=x;
    start_y_=y;
    return captured_=true;
  }
  bool Up(std::uint64_t now,float x,float y,bool blocked) {
    std::lock_guard lock(mutex_);
    if(!captured_)return false;
    captured_=false;
    const bool same=visible_&&std::hypot(x-start_x_,y-start_y_)<=.015f&&bounds_.Contains(x,y);
    const auto r=action_.PointerUp(now,visible_?visible_->target:AchievementTarget{},same,blocked);
    if(r.open)request_=r.open;
    return r.consumed;
  }
  std::optional<AchievementTarget> Take(std::uint64_t now,const AchievementTarget& actual,bool blocked) {
    std::lock_guard lock(mutex_);
    const auto r=request_;request_.reset();
    if(!r||!visible_||blocked||now>=visible_->until_ms||
       r->title!=actual.title||r->account!=actual.account||r->session!=actual.session)return {};
    return r;
  }
};
}