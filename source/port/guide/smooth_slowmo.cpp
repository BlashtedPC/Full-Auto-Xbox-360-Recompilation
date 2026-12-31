// Keep 60 frames a second while the game is in slow motion.
//
// The title draws one frame per simulation step and slows time by taking fewer steps (36 a second
// at 0.6 speed). This takes 60 steps a second at every speed and makes each step shorter instead.
// The step counter still goes up by one per step, so the absolute time the title derives from it is
// carried here. Set FA_NO_SMOOTH_SLOWMO to turn it off.
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <rex/ppc/hook.h>

#include "generated/default/full_auto_init.h"

REX_EXTERN(__imp__sub_8226F690);  // one pass of the main loop
REX_EXTERN(__imp__sub_8226F298);  // sets the game time (f1 = steps x step length)
REX_EXTERN(__imp__sub_8226F348);  // restarts the clock

namespace {
constexpr u32 kClock = 0x82750E40;     // step length, steps per second, step count
constexpr u32 kBaseRate = 0x826FC034;  // steps per second the title was started with
const bool kOff = std::getenv("FA_NO_SMOOTH_SLOWMO") != nullptr;

double offset = 0;  // game time minus (count x normal step)
u32 last_count = 0;

float Float(u32 bits) { float f; std::memcpy(&f, &bits, 4); return f; }
u32 Bits(float f) { u32 bits; std::memcpy(&bits, &f, 4); return bits; }
}  // namespace

REX_HOOK_RAW(sub_8226F690) {
  const float speed = Float(REX_LOAD_U32(ctx.r3.u32 + 44));
  const float base_rate = Float(REX_LOAD_U32(kBaseRate));
  if (!kOff && base_rate >= 20 && base_rate <= 240) {
    const bool slow = speed > 0.1f && speed < 0.999f;
    const float rate = slow ? base_rate / speed : base_rate;
    if (Bits(rate) != REX_LOAD_U32(kClock + 4)) {
      const float step = 1.0f / rate;
      REX_STORE_U32(kClock + 0, Bits(step));
      REX_STORE_U32(kClock + 4, Bits(rate));
      REX_STORE_U32(kClock + 28, Bits(step));
      for (u32 lane = 0; lane < 16; lane += 4) {
        REX_STORE_U32(kClock + 112 + lane, Bits(step));
        REX_STORE_U32(kClock + 128 + lane, Bits(rate));
      }
    }
  }
  __imp__sub_8226F690(ctx, base);
}

REX_HOOK_RAW(sub_8226F298) {
  const u32 count = REX_LOAD_U32(kClock + 8);
  const float step = Float(REX_LOAD_U32(kClock + 0));
  const float base_rate = Float(REX_LOAD_U32(kBaseRate));
  if (!kOff && base_rate >= 20 && base_rate <= 240) {
    const double normal = 1.0 / base_rate;
    const int taken = static_cast<int>(count - last_count);
    if (taken > -600 && taken < 600) offset += taken * (step - normal);
    ctx.f1.f64 = static_cast<float>(ctx.f1.f64 + (count * normal - count * double(step)) + offset);
  }
  last_count = count;
  __imp__sub_8226F298(ctx, base);
}

REX_HOOK_RAW(sub_8226F348) {
  offset = 0;
  __imp__sub_8226F348(ctx, base);
  last_count = REX_LOAD_U32(kClock + 8);
}

// The main thread waits here for the render thread to reach a frame. The console's loop paused
// between looks; recompiled it ran flat out, keeping a whole processor busy for most of every
// frame while the graphics threads needed it during fights. Look briefly, then sleep half a
// millisecond between looks, and let the original return at once. FA_SPIN_WAIT spins as before.
namespace {
void Nap() {
#ifdef _WIN32
  static const bool spin = std::getenv("FA_SPIN_WAIT") != nullptr;
  thread_local const HANDLE timer =
      CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
  LARGE_INTEGER due;
  due.QuadPart = -5000;  // 0.5 ms
  if (!spin && timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
    WaitForSingleObject(timer, INFINITE);
    return;
  }
#endif
  for (int i = 0; i < 32; ++i) _mm_pause();
}
}  // namespace

REX_EXTERN(__imp__sub_821A4088);
REX_HOOK_RAW(sub_821A4088) {
  constexpr u32 kReached = 0x82717CF4, kState = 0x82717CF8;
  const int32_t wanted = static_cast<int32_t>(ctx.r3.u32);
  for (u32 look = 1; static_cast<int32_t>(REX_LOAD_U32(kReached)) < wanted && REX_LOAD_U32(kState) != 3; ++look) {
    if (look < 64) {  // about 50 microseconds, for a frame that is nearly there
      for (int i = 0; i < 32; ++i) _mm_pause();
    } else {
      Nap();
      // The game's own yield: a closing game ends its threads there.
      const u64 r3 = ctx.r3.u64;
      __imp__NtYieldExecution(ctx, base);
      ctx.r3.u64 = r3;
    }
  }
  __imp__sub_821A4088(ctx, base);
}

// The rearview mirror stopped drawing 256 units back and used the reflections' coarser detail, so
// distant buildings and cars dropped out of it. Give its view more distance and the main view's
// detail; the title puts the detail setting back itself when the mirror is done. Set
// FA_STOCK_MIRROR to turn this off.
REX_EXTERN(__imp__sub_821A2980);  // makes a view from a camera description
REX_HOOK_RAW(sub_821A2980) {
  constexpr u32 kMirrorCall = 0x821B19EC;  // the mirror's call
  constexpr u32 kFar = 32, kDetailGain = 0x826FFD18;
  static const bool stock = std::getenv("FA_STOCK_MIRROR") != nullptr;
  if (!stock && static_cast<u32>(ctx.lr) == kMirrorCall && Float(REX_LOAD_U32(ctx.r3.u32 + kFar)) == 256.0f) {
    REX_STORE_U32(ctx.r3.u32 + kFar, Bits(1024.0f));
    REX_STORE_U32(kDetailGain, Bits(1.0f));
  }
  // Distant cars gained their tyres late. Hold the main view's detail twice as far out (the gain
  // scales distance, so less is finer). FA_STOCK_DETAIL turns this off.
  static const bool stock_detail = std::getenv("FA_STOCK_DETAIL") != nullptr;
  if (!stock_detail && static_cast<u32>(ctx.lr) != kMirrorCall &&
      Float(REX_LOAD_U32(ctx.r3.u32 + kFar)) == 16384.0f && Float(REX_LOAD_U32(kDetailGain)) == 1.0f)
    REX_STORE_U32(kDetailGain, Bits(0.5f));
  __imp__sub_821A2980(ctx, base);
}
