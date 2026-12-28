#pragma once
#include <cstdint>
#include <optional>
#include <utility>

namespace full_auto::streamer_obs {
// Deliberately separate from the wheel race arm and its mode set. This is only
// a paired countdown transition; by itself it cannot authorize public output.
template<class Native>
constexpr bool ExactDownBackStartFrame(const Native& frame,std::uint32_t expected) noexcept {
  return frame.runtime&&frame.profile&&frame.authority&&frame.round&&
     frame.round==frame.active_round&&frame.primary&&frame.stack&&frame.offline&&
     frame.mode==2&&frame.phase==expected;
}
template<class Native>
class DownBackObsArm {
 public:
  void Begin(Native frame,std::uint32_t requested) noexcept {
    pending_.reset();
    if(requested==2&&ExactDownBackStartFrame(frame,1))pending_=frame;
  }
  std::optional<Native> Complete(Native post) noexcept {
    auto pre=std::exchange(pending_,{});
    if(!pre||!ExactDownBackStartFrame(post,2)||
       pre->runtime!=post.runtime||pre->profile!=post.profile||
       pre->authority!=post.authority||pre->round!=post.round||
       pre->primary!=post.primary||pre->stack!=post.stack)return {};
    return post;
  }
 private:
  std::optional<Native> pending_;
};
}

