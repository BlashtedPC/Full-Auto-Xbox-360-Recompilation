#pragma once
#include <cstdint>
#include <optional>
#include <utility>
namespace full_auto::streamer_obs {
// Rampage-specific original pre/post fence. This is not a wheel admission,
// native tick/paint proof, profile assertion, or consent to publish.
template<class Frame> constexpr bool ExactRampageStartFrame(const Frame& f,std::uint32_t phase) noexcept {
  return f.runtime&&f.profile&&f.authority&&f.round&&f.round==f.active_round&&f.primary&&f.stack&&
      f.offline&&f.mode==5&&f.phase==phase;
}
template<class Frame> class RampageObsStartArm {
 public:
  void Begin(Frame f,std::uint32_t request) noexcept {
    pending_.reset();
    if(request==2&&ExactRampageStartFrame(f,1))pending_=f;
  }
  std::optional<Frame> Complete(Frame f) noexcept {
    const auto a=std::exchange(pending_,{});
    if(!a||!ExactRampageStartFrame(f,2)||a->runtime!=f.runtime||a->profile!=f.profile||
       a->authority!=f.authority||a->round!=f.round||a->primary!=f.primary||a->stack!=f.stack)return {};
    return f;
  }
 private:
  std::optional<Frame> pending_;
};
}

