#pragma once
#include "../track_setup_opener_projection.h"
#include "track-setup-control-bridge.h"
#include <array>
#include <limits>

namespace full_auto::menu {
// Calls are serialized by the native menu's input lock. Only Publish/Drain
// receive guest observations; host events work entirely from copied geometry.
class TrackSetupParentRoute {
  struct Receipt {
    TrackScopeFrame scene;
    TrackControl control;
    std::array<float,4> bounds;
  };
  TrackSetupControlBridge clicks_;
  std::optional<Receipt> latest_;
  std::uint64_t serial_{};
  static constexpr std::uint32_t kPoll=0x82350CF4,kFlags=0x400000FF;
  static bool Valid(const Receipt& r) {
    const auto& f=r.scene;
    return f.scope.surface==TrackSurface::parent&&f.scope.receiver&&f.scope.root&&
      f.scope.ui_thread&&f.scope.generation&&f.sampled_ms&&f.exact&&f.focused&&f.active&&!f.blocked&&
      r.control.sender&&r.control.element;
  }
  std::optional<TrackControl> Hit(std::uint64_t now,float x,float y) const {
    if(!latest_||now<latest_->scene.sampled_ms||now-latest_->scene.sampled_ms>80)return {};
    const auto& b=latest_->bounds;
    return x>=b[0]&&x<=b[2]&&y>=b[1]&&y<=b[3]?std::optional{latest_->control}:std::nullopt;
  }
  static std::span<const TrackControl> View(const std::optional<TrackControl>& choice) {
    return choice ? std::span<const TrackControl>(&*choice,1) : std::span<const TrackControl>{};
  }
 public:
  void Invalidate() {
    latest_.reset();
    clicks_.CancelFromHost();
  }
  void PublishFromNative(TrackScopeFrame scene,
                         const std::optional<TrackSetupRenderSample>& artwork) {
    if(!artwork||artwork->owner.receiver!=scene.scope.receiver||
       artwork->owner.root!=scene.scope.root||artwork->generation!=scene.scope.generation||
       !artwork->moment_ms||artwork->moment_ms>scene.sampled_ms||
       scene.sampled_ms-artwork->moment_ms>80||!artwork->exact_ancestry) {
      Invalidate();
      return;
    }
    scene.sampled_ms=artwork->moment_ms;
    const auto& b=artwork->bounds;
    const Receipt r{scene,{TrackAction::open_setup,artwork->owner.sender,artwork->element},b};
    if(!Valid(r)||!(b[0]>=0&&b[1]>=0&&b[2]<=1&&b[3]<=1&&b[0]<b[2]&&b[1]<b[3])||
       serial_==std::numeric_limits<std::uint64_t>::max()) {
      Invalidate();
      return;
    }
    if(!clicks_.PublishFromNative(++serial_,scene)) {
      Invalidate();
      return;
    }
    latest_=r;
  }
  // Host prompt checks may only receive a copied generation from the same
  // original Track Menu's fresh btnX projection. The child page, menu name,
  // widget address, or a renderer texture match do not create authority.
  std::optional<std::uint64_t> TrackSetupPromptGeneration(std::uint64_t now,
      std::uint64_t expected_generation,bool sole_surface) const {
    if(!sole_surface||!latest_||!expected_generation||!Valid(*latest_)||
       latest_->scene.scope.generation!=expected_generation||
       latest_->control.action!=TrackAction::open_setup||
       now<latest_->scene.sampled_ms||now-latest_->scene.sampled_ms>80)return {};
    return expected_generation;
  }
  bool Press(std::uint64_t now,float x,float y,bool sole_surface) {
    const auto hit=Hit(now,x,y);
    return clicks_.DownFromHost(now,sole_surface,View(hit));
  }
  void Drag() { clicks_.DragFromHost(); }
  bool Release(std::uint64_t now,float x,float y) {
    const auto hit=Hit(now,x,y);
    return clicks_.UpFromHost(now,View(hit));
  }
  std::uint16_t DrainFromNative(TrackScopeFrame live,std::uint64_t now,
      std::uint32_t pc,std::uint32_t flags,std::uint32_t calling_thread,
      bool has_output,bool competing,TrackControl eligible) {
    if(pc!=kPoll||flags!=kFlags||!calling_thread||calling_thread!=live.scope.ui_thread||
       !has_output) return 0;
    const auto action=clicks_.DrainAtNativePoll(live,now,true,competing,
                                                std::span<const TrackControl>(&eligible,1));
    return action==TrackAction::open_setup?kTrackSetupOpenKey:0;
  }
};
}