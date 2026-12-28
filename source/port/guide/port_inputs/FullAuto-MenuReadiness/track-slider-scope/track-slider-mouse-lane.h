#pragma once
#include "track-slider-artwork.h"

namespace full_auto::menu {
// Intended to run inside the host's menu-input lock. The host supplies a fresh,
// scoped original-widget snapshot on every call; this does not locate widgets,
// claim focus, change guest data, or synthesize a key on its own.
class TrackSliderMouseLane {
 public:
  bool Down(std::optional<TrackSliderLive> now,std::optional<SliderPoint> point,
            bool another_owner) {
    if(owes_release_)return true;
    if(another_owner||!now||!point)return false;
    owes_release_=transaction_.Down(*now,(*point)[0],(*point)[1]);
    return owes_release_;
  }
  void Motion(std::optional<TrackSliderLive> now,std::optional<SliderPoint> point,
              bool another_owner) {
    if(!owes_release_)return;
    if(another_owner||!now||!point)transaction_.Cancel();
    else transaction_.Move(*now,(*point)[0]);
  }
  bool Up(std::optional<TrackSliderLive> now,std::optional<SliderPoint> point,
          bool another_owner) {
    if(!owes_release_)return false;
    if(another_owner||!now||!point) {
      transaction_.Cancel();
      transaction_.Up({},0.f); // release stays with its original owner
    } else {
      transaction_.Up(*now,(*point)[0]);
    }
    owes_release_=false;
    return true;
  }
  void Invalidate() { transaction_.Cancel(); }
  bool Captured() const { return owes_release_; }
  std::optional<TrackSliderTransaction::Direction> Poll(
      std::optional<TrackSliderLive> now,bool native_empty,bool native_activity,
      bool another_pointer_pending) {
    if(!now||another_pointer_pending||native_activity) {
      transaction_.Cancel();
      return {};
    }
    return transaction_.Poll(*now,native_empty,false);
  }
 private:
  TrackSliderTransaction transaction_;
  bool owes_release_{};
};
}

