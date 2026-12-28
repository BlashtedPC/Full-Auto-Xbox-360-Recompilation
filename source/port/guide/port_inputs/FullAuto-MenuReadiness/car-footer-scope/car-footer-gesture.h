#pragma once
#include "car-footer-pick.h"
#include <utility>

namespace full_auto::menu {
// Keep ownership of a swallowed down until its matching up, even if the
// menu closes or focus is lost; never forward an unmatched up to its successor.
class CarFooterGesture {
  struct Pressed { CarFooterTarget target; int x{}, y{}; };
  struct Queued { CarFooterTarget target; uint64_t at{}; };
  std::optional<Pressed> press_;
  std::optional<Queued> next_;
  bool owns_release_{};
 public:
  bool Press(std::optional<CarFooterTarget> hit,int x,int y,bool eligible) {
    if (!eligible||!hit||owns_release_||next_) return false;
    owns_release_=true;
    press_=Pressed{*hit,x,y};
    return true;
  }
  void Move(int x,int y) {
    if (!press_) return;
    const auto dx=int64_t(x)-press_->x,dy=int64_t(y)-press_->y;
    if (dx>6||dx< -6||dy>6||dy< -6||dx*dx+dy*dy>36) press_.reset();
  }
  void Invalidate() { press_.reset(); next_.reset(); }
  bool Release(std::optional<CarFooterTarget> hit,int x,int y,uint64_t now,bool eligible) {
    if (!std::exchange(owns_release_,false)) return false;
    Move(x,y);
    if (eligible&&hit&&press_&&press_->target==*hit) next_=Queued{*hit,now};
    press_.reset();
    return true;
  }
  std::optional<CarFooterTarget> PendingTarget() const {
    return next_?std::optional(next_->target):std::nullopt;
  }
  std::optional<CarFooterIntent> Drain(std::optional<CarFooterTarget> live,uint64_t now,bool emptyStockPoll) {
    if (!next_) return {};
    if (!live||*live!=next_->target||now<next_->at||now-next_->at>80) {
      next_.reset();
      return {};
    }
    // A real key wins rather than being followed by an unintended second action.
    const auto action=std::exchange(next_,{})->target.intent;
    return emptyStockPoll?std::optional(action):std::nullopt;
  }
};
}

