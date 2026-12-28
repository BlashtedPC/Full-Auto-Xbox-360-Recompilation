#pragma once
#include "full_auto_obs_post_countdown.h"
#include <cmath>
#include <cstdint>
#include <optional>

namespace full_auto::streamer_obs {
// Bounded private producer fold, only for the callback proven to run during
// the original native offline phase-2 tick. No timer values leave this object.
// The caller must invalidate the previously published mailbox on denial.
enum class StockTickDisposition { kClear, kRetainPriorWithoutRenewal, kPublish };
struct StockTickDecision {
  StockTickDisposition disposition{StockTickDisposition::kClear};
  std::optional<PostCountdownHudEvidence> fresh{};
};
class StockActiveTickAdmission {
 public:
  void Invalidate() noexcept { scope_ = {}; previous_ms_ = 0; previous_tick_ = 0; progress_ = 0; }
  StockTickDecision Decide(PostCountdownHudEvidence sample,
      double original_elapsed, bool exact_native_post_countdown_active) noexcept {
    constexpr double threshold=.001;
    if (!exact_native_post_countdown_active || !sample.runtime_epoch ||
        !sample.authority_revision || !sample.attempt || !sample.at_ms ||
        !SupportedClocklessOfflineMode(sample.mode) || !std::isfinite(original_elapsed) ||
        original_elapsed<=0.) {
      Invalidate();
      return {};
    }
    const bool same=scope_.runtime_epoch==sample.runtime_epoch &&
       scope_.authority_revision==sample.authority_revision && scope_.attempt==sample.attempt &&
       scope_.mode==sample.mode;
    if (!same || sample.at_ms<previous_ms_ || sample.at_ms-previous_ms_>100 ||
        original_elapsed<previous_tick_) {
      scope_=sample;
      previous_ms_=sample.at_ms;
      previous_tick_=original_elapsed;
      progress_=0;
      return {};
    }
    // Repeated/duplicate/too-close ticks do not renew evidence indefinitely.
    if (sample.at_ms==previous_ms_ || original_elapsed-previous_tick_<=threshold)
      return progress_<3 ? StockTickDecision{} :
         StockTickDecision{StockTickDisposition::kRetainPriorWithoutRenewal,{}};
    previous_ms_=sample.at_ms;
    previous_tick_=original_elapsed;
    if (progress_<3) ++progress_;
    if (progress_<3) return {};
    return {StockTickDisposition::kPublish,sample};
  }
  // Optional-value form cannot distinguish a repeat from a withdraw and is
  // for pure inspection only. Publication users must consume Decide().
  std::optional<PostCountdownHudEvidence> Observe(PostCountdownHudEvidence sample,
      double original_elapsed,bool allowed) noexcept {
    return Decide(sample,original_elapsed,allowed).fresh;
  }
 private:
  PostCountdownHudEvidence scope_{};
  std::uint64_t previous_ms_=0;
  double previous_tick_=0;
  unsigned progress_=0;
};
}

