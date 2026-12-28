// Draws the single-player race view in one pass, and keeps split screen from
// waiting on the GPU.
//
// The console's 10 MB of EDRAM could not hold 1280x720 with 4x anti-aliasing, so
// the title drew every race frame as three 256-line strips and sent most objects
// up to three times. The title also has its own path without strips or
// anti-aliasing. These hooks select that path, which takes the repeated drawing
// away, and keep the split-screen surfaces that only the strip path creates.
#include <cstring>

#include <rex/logging/log_category.h>
#include <rex/ppc/hook.h>

#include "generated/default/full_auto_init.h"

REX_EXTERN(__imp__sub_821A4448);  // creates the render surfaces
REX_EXTERN(__imp__sub_821A3D80);  // chooses the video mode
REX_EXTERN(__imp__sub_821A2EE0);  // leaves split screen
REX_EXTERN(sub_8214F0F8);         // creates one surface
REX_EXTERN(__imp__sub_821DD9F8);  // draws the car shadow map
REX_EXTERN(__imp__sub_821ACB90);  // fills a texture with one color
REX_EXTERN(__imp__sub_821DEA20);  // copies the new shadows into the map

namespace {

constexpr u32 kStrips = 0x82717386;      // the race view is drawn in strips
constexpr u32 kWidescreen = 0x82717387;  // the 720p layout is in use
constexpr u32 kSplitColor = 0x82717D1C;
constexpr u32 kSplitDepth = 0x82717D18;
constexpr u32 kSplitDepthAsColor = 0x82717D10;

// The car shadow map, which split screen draws in its simpler mode 1.
constexpr u32 kShadowMode = 0x826FFCF0;
constexpr u32 kShadowMap = 0x827181C0;    // 512x512 texture
constexpr u32 kBlankShadow = 0x827181B4;  // 1x1 texture that always holds the blank color
constexpr u32 kGameView = 0x82719B8D;
constexpr u8 kViewWithoutShadowCopy = 10;

// Everything below runs on the guest render thread only.
bool creating_surfaces = false;
bool drawing_shadows = false;
u32 replaced_shadow_map = 0;

u32 Get(const u8* base, u32 address) {
  u32 value;
  std::memcpy(&value, base + address, sizeof(value));
  return _byteswap_ulong(value);
}

void Put(u8* base, u32 address, u32 value) {
  value = _byteswap_ulong(value);
  std::memcpy(base + address, &value, sizeof(value));
}

// The arguments the title uses for its split-screen half: 1280x368, 2x anti-aliasing.
u32 CreateSplitSurface(PPCContext context, u8* base, u32 format, u32 first_tile) {
  context.r1.u32 -= 0x200;
  const u32 placement = context.r1.u32 + 0x100;
  Put(base, placement, first_tile);
  Put(base, placement + 4, 0);
  Put(base, placement + 8, 0);
  Put(base, placement + 12, 0);
  context.r3.u64 = 1280;
  context.r4.u64 = 368;
  context.r5.u64 = format;
  context.r6.u64 = 1;
  context.r7.u64 = placement;
  sub_8214F0F8(context, base);
  return context.r3.u32;
}

}  // namespace

REX_HOOK_RAW(sub_821A3D80) {
  __imp__sub_821A3D80(ctx, base);
  if (creating_surfaces) {
    base[kStrips] = 0;
    base[kWidescreen] = 0;
  }
}

REX_HOOK_RAW(sub_821A4448) {
  creating_surfaces = true;
  __imp__sub_821A4448(ctx, base);
  creating_surfaces = false;
  base[kWidescreen] = 1;
  Put(base, kSplitColor, CreateSplitSurface(ctx, base, 0x1A2001B6, 0));
  Put(base, kSplitDepth, CreateSplitSurface(ctx, base, 0x2D200196, 736));
  Put(base, kSplitDepthAsColor, CreateSplitSurface(ctx, base, 0x2DA2ABA4, 736));
  REXSYS_INFO("Full Auto race view: one pass");
}

REX_HOOK_RAW(sub_821A2EE0) {
  __imp__sub_821A2EE0(ctx, base);
  base[kStrips] = 0;
}

// In split screen the title blanks its shadow map from the CPU every frame, and
// first waits for the GPU to finish the last one. It only needs a blank texture
// to start the new map from, so it gets the 1x1 one it already keeps, and the
// real map returns before the new shadows are copied into it.
void RestoreShadowMap(u8* base) {
  if (replaced_shadow_map) Put(base, kShadowMap, replaced_shadow_map);
  replaced_shadow_map = 0;
}

REX_HOOK_RAW(sub_821DD9F8) {
  drawing_shadows = base[kShadowMode] == 1 && base[kGameView] != kViewWithoutShadowCopy;
  __imp__sub_821DD9F8(ctx, base);
  drawing_shadows = false;
  RestoreShadowMap(base);
}

REX_HOOK_RAW(sub_821ACB90) {
  if (drawing_shadows && ctx.r3.u32 && ctx.r3.u32 == Get(base, kShadowMap)) {
    if (const u32 blank = Get(base, kBlankShadow)) {
      replaced_shadow_map = ctx.r3.u32;
      Put(base, kShadowMap, blank);
      return;
    }
  }
  __imp__sub_821ACB90(ctx, base);
}

REX_HOOK_RAW(sub_821DEA20) {
  RestoreShadowMap(base);
  __imp__sub_821DEA20(ctx, base);
}

// The title reads depth through a color surface, where the console swaps each
// pair of 40-sample columns, and undoes that when it copies depth and when it
// applies fog and depth blur. A column is 1/20 of the view's scale with 4x
// anti-aliasing and 1/40 without it.
void FullAutoDepthColumnStep(PPCRegister& step) {
  step.f64 = 0.02500000037252903;
}
