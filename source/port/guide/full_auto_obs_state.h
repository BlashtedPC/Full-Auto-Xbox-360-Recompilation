#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <limits>
#include <mutex>
#include <string>
#include <string_view>

namespace full_auto::streamer_obs {
using Clock = std::chrono::steady_clock;
enum class PublicPhase : std::uint8_t { kUnknown, kMainMenu, kRace };
inline constexpr std::string_view kBlank = R"({"schema":1,"activity":null})";
inline constexpr std::string_view kMenu = R"({"schema":1,"activity":"menu"})";
inline constexpr std::string_view kRace = R"({"schema":1,"activity":"race"})";
class State {
 public:
    // Both explicit settings are required. Returns the current publisher token.
    std::uint64_t Configure(bool streamer_mode, bool obs_overlay) {
        std::lock_guard lock(mutex_);
        const bool next = streamer_mode && obs_overlay;
        if (next != enabled_.load(std::memory_order_relaxed)) {
            RotateLocked();
            enabled_.store(next && generation_!=0,std::memory_order_release);
        }
        return generation_;
    }
    bool Enabled() const { return enabled_.load(std::memory_order_acquire); }
    // Call on guide reveal, focus loss, host/player change, or any non-public
    // transition. Old publishers cannot repopulate this generation.
    std::uint64_t Invalidate() {
        std::lock_guard lock(mutex_);
        RotateLocked();
        return generation_;
    }
    bool Publish(std::uint64_t generation, PublicPhase phase) {
        const auto now=Clock::now();
        return Publish(generation,phase,now,now);
    }
    bool Publish(std::uint64_t generation, PublicPhase phase, Clock::time_point observed) {
        // Sample here, after the caller has computed its observation timestamp.
        return Publish(generation,phase,observed,Clock::now());
    }
    bool Publish(std::uint64_t generation, PublicPhase phase,
                 Clock::time_point observed, Clock::time_point now) {
        std::lock_guard lock(mutex_);
        using namespace std::chrono_literals;
        if (!Enabled() || !generation || generation!=generation_ ||
            observed==Clock::time_point{} || observed>now || now-observed>1s ||
            (observed_!=Clock::time_point{} && observed<=observed_))
            return false;
        observed_=observed;
        if (phase!=PublicPhase::kMainMenu && phase!=PublicPhase::kRace) {
            // A trusted current unknown observation immediately strips output.
            phase_=PublicPhase::kUnknown;
            return false;
        }
        phase_=phase;
        return true;
    }
    std::string Json(Clock::time_point now=Clock::now()) const {
        std::lock_guard lock(mutex_);
        using namespace std::chrono_literals;
        if (!Enabled() || observed_==Clock::time_point{} || observed_>now || now-observed_>1s)
            return std::string(kBlank);
        return std::string(phase_==PublicPhase::kMainMenu?kMenu:phase_==PublicPhase::kRace?kRace:kBlank);
    }
 private:
    void RotateLocked() {
        if (generation_==(std::numeric_limits<std::uint64_t>::max)()) generation_=0;
        else if (generation_) ++generation_;
        if (!generation_) enabled_.store(false,std::memory_order_release);
        phase_=PublicPhase::kUnknown;
        observed_={};
    }
    mutable std::mutex mutex_;
    std::atomic<bool> enabled_{false};
    std::uint64_t generation_=1;
    PublicPhase phase_=PublicPhase::kUnknown;
    Clock::time_point observed_{};
};
}

