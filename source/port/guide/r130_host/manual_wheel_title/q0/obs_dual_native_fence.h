#pragma once
#include "full_auto_obs_post_countdown.h"
#include <array>
namespace full_auto::streamer_obs {
using DualNativeProofLease=std::array<std::uint64_t,7>;
// Order: runtime epoch, authority revision, current attempt, wall sample,
// offline mode, current Guide demand-generation, native revocation fence.
inline constexpr bool MatchesDualNativeScope(const DualNativeProofLease& lease,
    std::uint64_t epoch,std::uint64_t authority,std::uint64_t attempt,std::uint64_t mode,
    std::uint64_t demand,std::uint64_t fence) noexcept {
  return epoch&&authority&&attempt&&(demand&1)&&fence&&fence!=UINT64_MAX&&
    SupportedClocklessOfflineMode(mode)&&lease[0]==epoch&&lease[1]==authority&&
    lease[2]==attempt&&lease[4]==mode&&lease[5]==demand&&lease[6]==fence;
}
inline constexpr bool FreshDualNativeProof(const DualNativeProofLease& lease,
    std::uint64_t epoch,std::uint64_t authority,std::uint64_t attempt,std::uint64_t mode,
    std::uint64_t demand,std::uint64_t fence,std::uint64_t now) noexcept {
  return MatchesDualNativeScope(lease,epoch,authority,attempt,mode,demand,fence)&&
    ProvenMatchingOfflineAttempt({lease[0],lease[1],lease[2],lease[3],lease[4]},
                                 epoch,authority,attempt,now)!=0;
}
}
