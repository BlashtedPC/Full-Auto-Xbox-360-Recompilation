#pragma once
#include <cstdint>
#include <optional>

namespace full_auto {
struct CrashOwner {
  std::uint64_t race;
  std::uint32_t local_player;
  std::uint32_t pad;
  bool operator==(const CrashOwner&) const = default;
};

enum class CrashLifecycle { dying, respawned };
enum class CrashLedCommand { red, off };
struct CrashLedOutput {
  std::uint32_t pad;
  CrashLedCommand command;
};

// Only the confirmed native local-player event bridge may call Observe.
// A lifecycle event for an AI, remote player, spectator or replay must never
// reach this interface. Configure cancels pending output on context changes.
class CrashLightbar {
 public:
  static constexpr std::uint64_t kHalfCycleMs = 250;

  void Configure(std::optional<CrashOwner> owner) {
    if (owner && (owner->race == 0 || owner->pad == 0)) owner.reset();
    if (owner == owner_) return;
    owner_ = owner;
    if (red_pad_) reset_pending_ = true;
    crash_start_.reset();
    last_event_.reset();
  }

  void Observe(CrashOwner source, CrashLifecycle event, std::uint64_t now) {
    if (!owner_ || source != *owner_ || (last_event_ && now < *last_event_)) return;
    last_event_ = now;
    if (event == CrashLifecycle::respawned) {
      crash_start_.reset();
    } else if (!crash_start_) {
      crash_start_ = now;
    }
  }

  // Emit at most one update per tick. The caller must acknowledge success,
  // never commit a failed transport write. Retry failed writes on later ticks.
  std::optional<CrashLedOutput> Next(std::uint64_t now, bool foreground) const {
    bool want_red = foreground && owner_ && crash_start_ && now >= *crash_start_ &&
                    ((now - *crash_start_) / kHalfCycleMs) % 2 == 0;
    if (red_pad_ && (reset_pending_ || !want_red || !owner_ || *red_pad_ != owner_->pad))
      return CrashLedOutput{*red_pad_, CrashLedCommand::off};
    if (want_red && !red_pad_)
      return CrashLedOutput{owner_->pad, CrashLedCommand::red};
    return {};
  }

  void Committed(CrashLedOutput output) {
    if (output.command == CrashLedCommand::red)
      red_pad_ = output.pad;
    else if (red_pad_ && *red_pad_ == output.pad) {
      red_pad_.reset();
      reset_pending_ = false;
    }
  }

  void Disconnected(std::uint32_t pad) {
    if (red_pad_ && *red_pad_ == pad) {
      red_pad_.reset();
      reset_pending_ = false;
    }
    if (owner_ && owner_->pad == pad) Configure(std::nullopt);
  }

 private:
  std::optional<CrashOwner> owner_;
  std::optional<std::uint64_t> crash_start_;
  std::optional<std::uint64_t> last_event_;
  std::optional<std::uint32_t> red_pad_;
  bool reset_pending_ = false;
};
}  // namespace full_auto

