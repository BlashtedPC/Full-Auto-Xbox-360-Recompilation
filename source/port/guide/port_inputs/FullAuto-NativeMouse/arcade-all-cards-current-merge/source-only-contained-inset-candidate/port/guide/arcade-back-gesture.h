#pragma once
#include <array>
#include <cstdint>
#include <cmath>
#include <optional>

namespace full_auto::submenu {
struct BackOwner {
  uint32_t scene{},root{},sender{},resolved_root{},resolved_sender{};
  uint64_t generation{};
  auto operator==(const BackOwner&) const -> bool = default;
};
struct BackSample {
  BackOwner owner;
  uint64_t frame{}, millis{};
  bool foreground{},render_fresh{},modal{},focus{},point_inside{},overlap{},home{},native_action_ready{true};
};
class BackGesture {
 public:
  bool Down(const BackSample& sample) {
    if (swallowed_) return true;
    queued_.reset();
    if (!Owned(sample)) return false;
    swallowed_=true;
    candidate_ = Hittable(sample) ? std::optional{sample} : std::nullopt;
    return true;
  }
  bool Up(const BackSample& sample, bool still_click) {
    if (!swallowed_) return false;
    swallowed_=false;
    if (still_click && candidate_ && Hittable(sample) && Matches(*candidate_,sample,650))
      queued_=sample;
    candidate_.reset();
    return true;
  }
  void Cancel() { candidate_.reset(); queued_.reset(); }
  std::optional<BackOwner> Drain(const BackSample& latest,bool native_ui_thread, bool native_root_ready) {
    auto pending=queued_;
    queued_.reset();
    if (!pending || !native_ui_thread || !native_root_ready ||
        !Hittable(latest) || !Matches(*pending,latest,100)) return {};
    return latest.owner;
  }
 private:
  static bool Owned(const BackSample& s) {
    const auto& b=s.owner;
    return s.foreground && !s.home && s.focus && !s.modal && s.render_fresh &&
      s.frame && b.scene && b.root && b.sender && b.root!=b.sender &&
      b.resolved_root && b.resolved_sender && b.resolved_root!=b.resolved_sender && b.generation;
  }
  static bool Hittable(const BackSample& s) { return Owned(s) && s.native_action_ready && s.point_inside && !s.overlap; }
  static bool Matches(const BackSample& earlier,const BackSample& later,uint64_t age) {
    return earlier.owner==later.owner && earlier.frame<=later.frame &&
      earlier.millis<=later.millis && later.millis-earlier.millis<=age;
  }
  bool swallowed_{};
  std::optional<BackSample> candidate_,queued_;
};
}
