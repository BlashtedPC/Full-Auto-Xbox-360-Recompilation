// Keep 60 frames a second while the game is in slow motion.
//
// The title draws one frame per simulation step and slows time by taking fewer steps (36 a second
// at 0.6 speed). This takes 60 steps a second at every speed and makes each step shorter instead.
// The step counter still goes up by one per step, so the absolute time the title derives from it is
// carried here. Set FA_NO_SMOOTH_SLOWMO to turn it off.
#include <cstdlib>
#include <cstring>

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
// between looks; recompiled it runs flat out and takes speed from the other thread on its core,
// which the graphics threads need during fights. Wait with real pauses, then let the original
// return at once.
REX_EXTERN(__imp__sub_821A4088);
REX_HOOK_RAW(sub_821A4088) {
  constexpr u32 kReached = 0x82717CF4, kState = 0x82717CF8;
  const int32_t wanted = static_cast<int32_t>(ctx.r3.u32);
  for (u32 look = 1; static_cast<int32_t>(REX_LOAD_U32(kReached)) < wanted && REX_LOAD_U32(kState) != 3; ++look) {
    for (int i = 0; i < 32; ++i) _mm_pause();
    if (!(look & 1023)) {
      // The game's own yield: a closing game ends its threads there.
      const u64 r3 = ctx.r3.u64;
      __imp__NtYieldExecution(ctx, base);
      ctx.r3.u64 = r3;
    }
  }
  __imp__sub_821A4088(ctx, base);
}
