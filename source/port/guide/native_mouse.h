#pragma once

#include <rex/ppc/context.h>
#include <cstddef>

namespace rex::ui { class IUISystem; }

namespace full_auto {
void InstallNativeMouse(rex::ui::IUISystem& ui);
void RemoveNativeMouse();
void ResetNativeMouse();
void UpdateNativeMouseFocus(bool allowed);
bool HasNativeInRaceMenuShownRecently();
bool TakeNativeMouseActivity();
// Shift is held in a race: the boost button.
bool RaceBoostHeld();
// Arrow keys held on car select, which turn the camera: 1 left, 2 right, 4 up, 8 down.
unsigned CarCameraArrows();
// A row of menu tiles is on screen.
bool TileRowShowing();
// Button pictures the game has just drawn that have no keyboard version of their own (LT, RT,
// Y, and B in message boxes). code is the menu key event the button sends; the quad is the
// whole picture, as a fraction of the game picture, and the button sits in its left square.
struct LegendGlyph { unsigned short code; float x0, y0, x1, y1; };
std::size_t RecentLegendGlyphs(LegendGlyph* out, std::size_t max);
// The online lobby's player list is on screen.
bool LobbyListShown();
bool IsNativeHomeHudReady();
unsigned long long SteamNativeHomeScope();
void ApplySteamNativePointer(unsigned edge, float x, float y);
}  // namespace full_auto

void FullAutoNativeMenuTick(PPCContext& context);


#ifdef _WIN32
#include "native_prompt_input_intent.h"
namespace full_auto {
std::optional<menu::NativePromptScope> SampleHomeNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch);
std::optional<menu::NativePromptScope> SampleCarNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch);
std::optional<menu::NativePromptScope> SamplePauseMainSelectNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch);
std::optional<menu::NativePromptScope> SampleArcadeBackNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch);
std::optional<menu::NativePromptScope> SamplePauseSettingsNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch);
std::optional<menu::NativePromptScope> SampleLoadoutNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch);
std::optional<menu::NativePromptScope> SampleTrackNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch);
}
#endif
