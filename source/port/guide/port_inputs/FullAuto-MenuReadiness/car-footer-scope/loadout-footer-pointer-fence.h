#pragma once
#include "car-footer-gesture.h"

namespace full_auto::menu {
// A screen can contain stock pointer fallback ("any click means Accept").
// Hold each accepted host edge pair on one lane, even across invalidation.
// Never dispatch a secondary click ahead of the native key already queued.
class LoadoutFooterPointerFence {
 public:
  bool Edge(CarFooterGesture& gesture, bool down,
            std::optional<CarFooterTarget> hit,int x,int y,uint64_t now,
            bool eligible,bool live_pixels) {
    if (!down) {
      const bool owned=std::exchange(owns_down_,false);
      return gesture.Release(hit,x,y,now,eligible)||owned;
    }
    if (owns_down_) return true;
    const bool accepted=gesture.Press(hit,x,y,eligible);
    owns_down_=accepted||(eligible&&live_pixels);
    return owns_down_;
  }
 private:
  bool owns_down_{};
};
}
