/**
 * @file        gpu/present_thread.cpp
 * @brief       The present thread of GraphicsSystem
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#include <algorithm>
#ifdef _WIN32
#include <windows.h>
#endif
#include <optional>
#include <thread>

#include <rex/logging/log_category.h>

#include "gpu/present_timer.h"

#include "gpu/graphics_state.h"

namespace rex::gpu {

namespace {

// The native title already tracks race transitions for its immediate-present
// policy. Use only this atomically published, read-only flag. If the optional
// title capability is absent, preserve the original wait behavior everywhere.
bool BoundedRacePresentScope() noexcept {
#ifdef _WIN32
  using Query = unsigned (*)() noexcept;
  static const auto query = reinterpret_cast<Query>(
      GetProcAddress(GetModuleHandleW(nullptr), "FullAutoPresentRaceScopeV1"));
  return query && query() == 1u;
#else
  return false;
#endif
}


constexpr u32 kFrameWaitMs = 100;
constexpr auto kSkipDelay = std::chrono::milliseconds(5);
constexpr auto kSleepStep = std::chrono::milliseconds(20);

void SleepUntil(std::chrono::steady_clock::time_point deadline, const std::stop_token& stop) {
  while (!stop.stop_requested()) {
    const auto now = std::chrono::steady_clock::now();
    if (now >= deadline) {
      return;
    }
    std::this_thread::sleep_for(
        std::min<std::chrono::steady_clock::duration>(deadline - now, kSleepStep));
  }
}

}  // namespace

void GraphicsSystem::State::PresentLoop(const std::stop_token& stop) {
  using Clock = std::chrono::steady_clock;
  auto next_present = Clock::now();
  auto last_successful_begin = Clock::time_point{};
  constexpr auto hard_period = std::chrono::ceil<Clock::duration>(
      std::chrono::duration<int, std::ratio<1, 30>>(1));
  std::optional<detail::StartTimer> timer;
  while (!stop.stop_requested()) {
    const bool strict_30 = owner.GetSettings().frame_limit.Get() == 30.0;
    const bool bounded = strict_30 && last_successful_begin != Clock::time_point{} && BoundedRacePresentScope();
    u32 wait_ms = kFrameWaitMs;
    if (bounded) {
      // Do not let a delayed guest swap extend the host presentation wait
      // past the next strict-30 gate. No guest timer or swap is synthesized.
      const auto budget = std::chrono::duration_cast<std::chrono::milliseconds>(
          last_successful_begin + hard_period - Clock::now()).count();
      wait_ms = static_cast<u32>(std::clamp<decltype(budget)>(budget, 0, kFrameWaitMs));
    }
    rex::gpu::FrameStatus status = driver->WaitForFrame(wait_ms);
    if (strict_30 && last_successful_begin != Clock::time_point{}) {
      // Let the producer wait overlap the strict host cap, then wait any
      // remainder before presenting.
      if (!timer) {
        timer.emplace();
      }
      timer->Wait(last_successful_begin + hard_period, stop, SleepUntil);
      if (stop.stop_requested()) {
        return;
      }
    }
    // A genuine swap may arrive during the cap wait. Allow at most a 1 ms race-only grace
    // when the bounded poll timed out; never fabricate a guest frame.
    if (bounded && !status.new_frame) {
      status = driver->WaitForFrame(1);
    }
    if (status.new_frame) {
      CountFrame();
    }

    bool resize = false;
    u32 new_width = 0;
    u32 new_height = 0;
    std::optional<NativeWindow> new_window;
    {
      std::lock_guard lock(resize_mutex);
      resize = resize_pending;
      new_width = width;
      new_height = height;
      resize_pending = false;
      new_window.swap(window_pending);
    }
    if (new_window) {
      if (auto replaced = driver->SetSurface(*new_window); !replaced) {
        REXGPU_WARN("the graphics driver did not take the new window, {}",
                    replaced.error().message);
      }
    }
    if (resize) {
      driver->ResizeSurface(new_width, new_height);
    }

    const auto begin_attempt = strict_30 ? Clock::now() : Clock::time_point{};
    if (!driver->BeginPresent()) {
      SleepUntil(std::chrono::steady_clock::now() + kSkipDelay, stop);
      continue;
    }
    last_successful_begin = begin_attempt;
    {
      std::lock_guard lock(hook_mutex);
      if (overlay_hook) {
        overlay_hook(*driver);
      }
    }
    driver->EndPresent();

    const f64 limit = owner.GetSettings().frame_limit.Get();
    const auto now = std::chrono::steady_clock::now();
    if (strict_30) {
      // No absolute-train catch-up after a late producer or long present.
      // Retain a sane reference if the player changes to another cap later.
      next_present = now;
    } else if (limit > 0.0) {
      const auto period = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
          std::chrono::duration<f64>(1.0 / limit));
      next_present += period;
      if (next_present + period < now) {
        next_present = now;
      }
      SleepUntil(next_present, stop);
    } else {
      next_present = now;
    }
  }
}

}  // namespace rex::gpu
