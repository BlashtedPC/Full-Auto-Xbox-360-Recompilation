#pragma once
#include "crash_lightbar.h"
#include <SDL3/SDL.h>

namespace full_auto {
inline bool SonyRgbPad(SDL_Gamepad* pad, std::uint32_t expected) {
  if (!pad || !expected || SDL_GetGamepadID(pad) != expected ||
      !SDL_GamepadConnected(pad) || SDL_GetGamepadVendor(pad) != 0x054c)
    return false;
  // SDL shares PS5 button mappings with the PlayStation Access controller.
  // Its indicator is not a DualSense/DualShock crash light bar. This does
  // not change its input or accessibility behavior.
  constexpr Uint16 playstation_access_product = 0x0e5f;
  if (SDL_GetGamepadProduct(pad) == playstation_access_product) return false;
  auto const type = SDL_GetRealGamepadType(pad);
  return (type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5) &&
    SDL_GetBooleanProperty(SDL_GetGamepadProperties(pad),
                           SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN, false);
}

inline bool SendCrashLed(SDL_Gamepad* pad, CrashLedOutput output) {
  if (!SonyRgbPad(pad, output.pad)) return false;
  const Uint8 red = output.command == CrashLedCommand::red ? 255 : 0;
  return SDL_SetGamepadLED(pad, red, 0, 0);
}
} // namespace full_auto
