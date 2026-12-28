#pragma once

#include <rex/ppc/context.h>

namespace rex::ui { class IUISystem; }

namespace full_auto {
void InstallNativeMouse(rex::ui::IUISystem& ui);
void RemoveNativeMouse();
void ResetNativeMouse();
void UpdateNativeMouseFocus(bool allowed);
bool HasNativeInRaceMenuShownRecently();
bool TakeNativeMouseActivity();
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
std::optional<menu::NativePromptScope> SampleTrackParentHintNativePromptScope(
    rex::ui::IUISystem& ui,std::uint64_t title_epoch,std::uint64_t binding_epoch);
}
#endif
