#pragma once
#include "sdl_crash_route.h"
#include <array>
#include <atomic>
#include <mutex>

namespace full_auto {
// Hooks publish per-user state from the game thread. SDL is touched only by the
// UI/input thread. Title reset advances the scene epoch and invalidates all
// outstanding events, including callbacks delivered after a race is closed.
class CrashLightbarBridge {
 public:
  using Epoch = std::uint64_t;
  Epoch EpochForCurrentRace() const { return epoch_.load(std::memory_order_acquire); }

  void ResetRace() {
    std::lock_guard guard(mutex_);
    for (auto& entry : signals_) entry = {};
    epoch_.fetch_add(1, std::memory_order_release);
  }

  // Caller must supply local ownership from the verified title's roster,
  // not a keyboard/gamepad enumeration ordinal. actor identifies the native
  // player record; pack is the vehicle attached to that record.
  void Observe(Epoch epoch, unsigned user, std::uint32_t actor, std::uint32_t pack,
               CrashLifecycle event, std::uint64_t now) {
    if (user>=signals_.size() || !actor || !pack) return;
    std::lock_guard guard(mutex_);
    if (epoch!=EpochForCurrentRace()) return;
    auto& s=signals_[user];
    if (s.epoch==epoch && now<s.time_ms) return;
    if (event==CrashLifecycle::dying) {
      if (s.epoch==epoch && s.actor==actor && s.pack==pack && s.dying) return;
      s={epoch,actor,pack,now,true};
    } else if (s.epoch==epoch && s.actor==actor && s.pack==pack) {
      s={epoch,actor,pack,now,false};
    }
  }

  // live/foreground are from the host UI's trusted scene/window state. Ticks
  // and ClearOutput are serialized on the window/UI thread.
  void Tick(rex::hid::IInputSystem& hid, std::uint64_t now, bool live, bool foreground) {
    std::lock_guard output_guard(output_mutex_);
    std::array<Signal,rex::hid::IInputSystem::kMaxUsers> current;
    Epoch epoch;
    {
      std::lock_guard guard(mutex_);
      current=signals_;
      epoch=EpochForCurrentRace();
    }
    for (unsigned user=0;user<current.size();++user) {
      const auto& event=current[user];
      auto& lane=lanes_[user];
      if (!live || !event.dying || event.epoch!=epoch) {
        lane.light.Configure(std::nullopt);
        lane.event={}; lane.pad=0; lane.owned_this_event=false;
        FlushCrashLed(lane.light,now,false);
        continue;
      }
      // Re-evaluate only during an actual crash; never route the crash to a
      // different device on plug/unplug or after a player changes input.
      if (event!=lane.event) {
        lane.event=event;
        lane.owned_this_event=false;
        lane.light.Configure(std::nullopt);
        lane.pad=foreground ? UniqueAssignedSonyPad(hid,user) : 0;
        lane.next_check_ms=now+50;
        if (lane.pad) {
          lane.owned_this_event=true;
          const CrashOwner owner{event.epoch, user, lane.pad};
          lane.light.Configure(owner);
          lane.light.Observe(owner,CrashLifecycle::dying,event.time_ms);
        }
      } else if (foreground && now>=lane.next_check_ms) {
        lane.next_check_ms=now+50;
        const auto pad=UniqueAssignedSonyPad(hid,user);
        // Retry the initial lookup if the nonblocking HID snapshot was busy;
        // once an owner was selected, never retarget the event to a new pad.
        if (!lane.pad && !lane.owned_this_event && pad) {
          lane.pad=pad;
          lane.owned_this_event=true;
          const CrashOwner owner{event.epoch, user, pad};
          lane.light.Configure(owner);
          lane.light.Observe(owner,CrashLifecycle::dying,event.time_ms);
        } else if (lane.pad && lane.pad!=pad) {
          lane.pad=0;
          lane.light.Configure(std::nullopt);
        }
      }
      FlushCrashLed(lane.light,now,foreground && lane.pad);
    }
  }

  void ClearOutput(std::uint64_t now) {
    ResetRace();
    std::lock_guard output_guard(output_mutex_);
    for (auto& lane : lanes_) {
      lane.event={};
      lane.pad=0; lane.owned_this_event=false;
      lane.light.Configure(std::nullopt);
      FlushCrashLed(lane.light,now,false);
    }
  }

 private:
  struct Signal {
    Epoch epoch{};
    std::uint32_t actor{}, pack{};
    std::uint64_t time_ms{};
    bool dying{};
    bool operator==(const Signal&) const = default;
  };
  struct Lane {
    Signal event;
    std::uint32_t pad{};
    bool owned_this_event{};
    std::uint64_t next_check_ms{};
    CrashLightbar light;
  };
  std::atomic<Epoch> epoch_{1};
  std::mutex mutex_, output_mutex_;
  std::array<Signal,rex::hid::IInputSystem::kMaxUsers> signals_{};
  std::array<Lane,rex::hid::IInputSystem::kMaxUsers> lanes_{};
};
} // namespace full_auto

