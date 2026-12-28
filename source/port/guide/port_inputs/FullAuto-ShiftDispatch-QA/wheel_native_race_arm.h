#pragma once
#include "active_stock_drive_proof.h"
#include <optional>
namespace full_auto::driving {
inline constexpr std::uint32_t kObservedLapKnockoutMode=4;
struct NativeDriveStartFrame {
  std::uint64_t runtime{},profile{},authority{};
  std::uint32_t round{},active_round{},primary{},stack{},mode{},phase{};
  bool offline{};
  constexpr bool ReadyFor(std::uint32_t expected_phase)const noexcept {
    return runtime&&profile&&authority&&round&&round==active_round&&primary&&stack&&offline&&
      phase==expected_phase&&(mode<=1||mode==kObservedLapKnockoutMode);
  }
};
class WheelNativeRaceArm {
 public:
  // Call only at the original, owned phase transition prologue. No points,
  // player account identity assertions, or cosmetics depend on this bridge.
  void Begin(NativeDriveStartFrame s,std::uint32_t requested)noexcept {
    pending_.reset();
    if(requested==2&&s.ReadyFor(1))pending_=s;
  }
  std::optional<ExactLocalRace> Complete(NativeDriveStartFrame post,
                                        std::uint64_t exact_attempt)noexcept{
    const auto before=std::exchange(pending_,{});
    if(!before||!exact_attempt||!post.ReadyFor(2)||
       before->runtime!=post.runtime||before->profile!=post.profile||
       before->authority!=post.authority||before->round!=post.round||
       before->primary!=post.primary||before->mode!=post.mode||
       before->stack!=post.stack)return {};
    return ExactLocalRace{post.runtime,post.profile,post.authority,exact_attempt,
                          post.round,post.primary};
  }
 private:
  std::optional<NativeDriveStartFrame> pending_;
};
}
