#pragma once
#include "sdl_crash_led.h"
#include <rex/hid/input_system.h>
#include <memory>

namespace full_auto {
struct JoystickLock {
  JoystickLock() { SDL_LockJoysticks(); }
  ~JoystickLock() { SDL_UnlockJoysticks(); }
  JoystickLock(const JoystickLock&) = delete;
  JoystickLock& operator=(const JoystickLock&) = delete;
};

inline std::uint32_t UniqueSonyPad(std::uint16_t vendor, std::uint16_t product) {
  if (vendor != 0x054c || !product) return 0;
  JoystickLock guard;
  int count=0;
  const std::unique_ptr<SDL_JoystickID, void(*)(void*)> ids(SDL_GetGamepads(&count), SDL_free);
  if (!ids) return 0;
  std::uint32_t match=0;
  for (int i=0; i<count; ++i) {
    const auto instance=ids.get()[i];
    auto* pad=SDL_GetGamepadFromID(instance);
    if (SDL_GetGamepadVendorForID(instance)!=vendor ||
        SDL_GetGamepadProductForID(instance)!=product) continue;
    // A second physical candidate makes the SDK's vendor+product answer
    // ambiguous. Do not route an effect to either pad in that case.
    if (match || !SonyRgbPad(pad,instance)) return 0;
    match=instance;
  }
  return match;
}

inline std::uint32_t UniqueAssignedSonyPad(rex::hid::IInputSystem& hid, unsigned user) {
  if (user >= rex::hid::IInputSystem::kMaxUsers) return 0;
  const auto info = hid.GetPadInfo(user); // Complete before taking SDL's joystick lock.
  if (!info || info->vendor != 0x054c || !info->product) return 0;
  return UniqueSonyPad(info->vendor, info->product);
}

inline bool FlushCrashLed(CrashLightbar& lights, std::uint64_t now, bool foreground) {
  const auto next=lights.Next(now,foreground);
  if (!next) return true;
  JoystickLock guard;
  auto* pad=SDL_GetGamepadFromID(next->pad);
  if (!pad || !SDL_GamepadConnected(pad)) {
    lights.Disconnected(next->pad);
    return false;
  }
  if (!SendCrashLed(pad,*next)) return false;
  lights.Committed(*next);
  return true;
}
} // namespace full_auto

