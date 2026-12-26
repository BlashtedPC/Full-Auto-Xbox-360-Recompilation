#pragma once
#include "track-setup-route-fence.h"
#include <mutex>
#include <span>

namespace full_auto::menu {
enum class TrackAction : std::uint8_t { open_setup, back, reset, accept, decrease, increase };

struct TrackControl {
  TrackAction action{};
  std::uint32_t sender{}, element{};
  friend bool operator==(const TrackControl&,const TrackControl&)=default;
};

// The host is given hit identities from copied, clipped artwork only.
// Guest-side polling must separately enumerate currently eligible native controls.
class TrackSetupControlBridge {
  std::mutex mutex_;
  TrackSetupRouteFence fence_;
  std::optional<TrackControl> selected_;
  bool captured_{}, released_{};
  static bool Valid(TrackControl c, TrackSurface s) {
    if (!c.sender || !c.element) return false;
    if (s==TrackSurface::parent) return c.action==TrackAction::open_setup;
    switch(c.action) {
      case TrackAction::back: case TrackAction::reset: case TrackAction::accept:
      case TrackAction::decrease: case TrackAction::increase: return true;
      default: return false;
    }
  }
 public:
  bool PublishFromNative(std::uint64_t serial, TrackScopeFrame frame) {
    std::lock_guard lock(mutex_);
    return fence_.Publish(serial,frame);
  }
  void CancelFromHost() {
    std::lock_guard lock(mutex_);
    selected_.reset();
    fence_.Invalidate();
  }
  bool DownFromHost(std::uint64_t now, bool sole_surface,
                    std::span<const TrackControl> hits) {
    std::lock_guard lock(mutex_);
    if (captured_) return true;
    released_=false;
    selected_=hits.size()==1?std::optional{hits.front()}:std::nullopt;
    captured_=fence_.Down(now,sole_surface,selected_.has_value());
    if (!captured_) selected_.reset();
    return captured_;
  }
  void DragFromHost() {
    std::lock_guard lock(mutex_);
    if(captured_) selected_.reset();
  }
  bool UpFromHost(std::uint64_t now,std::span<const TrackControl> hits) {
    std::lock_guard lock(mutex_);
    if(!captured_) return false;
    const bool same=selected_&&hits.size()==1&&hits.front()==*selected_;
    if(!same) selected_.reset();
    released_=true;
    captured_=false;
    return fence_.Up(now,same);
  }
  std::optional<TrackAction> DrainAtNativePoll(
      TrackScopeFrame native,std::uint64_t now,bool exact_poll,bool competing,
      std::span<const TrackControl> eligible) {
    std::lock_guard lock(mutex_);
    if(!released_) return {};
    released_=false;
    const auto chosen=selected_;
    selected_.reset();
    unsigned matches=0;
    if (chosen&&Valid(*chosen,native.scope.surface)) {
      for (const auto& c:eligible) if(c==*chosen&&++matches>1)break;
    }
    if (!fence_.Drain(native,now,exact_poll,competing||matches!=1)) return {};
    return chosen->action;
  }
};
}