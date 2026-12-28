#pragma once
#include <cstdint>
#include <optional>
namespace full_auto::streamer_obs {
// Internal scalar bridge. Account identities, guest pointers, result records,
// and scores do not cross into the OBS state/transport.
struct PostCountdownHudEvidence {
    std::uint64_t runtime_epoch{}, authority_revision{}, attempt{}, at_ms{};
    std::uint64_t mode{};
};
inline constexpr bool SupportedClocklessOfflineMode(std::uint64_t mode) noexcept {
    // Independently inspected exact TU1 offline Circuit / Point-to-Point only.
    return mode==0 || mode==1;
}
inline constexpr std::uint64_t ProvenMatchingOfflineAttempt(
    const PostCountdownHudEvidence& e, std::uint64_t epoch, std::uint64_t authority,
    std::uint64_t attempt, std::uint64_t now_ms) noexcept {
    if(!epoch||!authority||!attempt||!e.at_ms||e.at_ms>now_ms||now_ms-e.at_ms>100||
       e.runtime_epoch!=epoch||e.authority_revision!=authority||e.attempt!=attempt||
       !SupportedClocklessOfflineMode(e.mode))return 0;
    return attempt;
}
// Renderer/UI may consume scalar evidence, never query native guest memory
// here. The exact TU1 phase-two stock tick is the sole producer.
void RequestStockTickObsProof(bool enable) noexcept;
std::uint64_t ReadVerifiedPostCountdownObsAttempt(const void* runtime) noexcept;
}

