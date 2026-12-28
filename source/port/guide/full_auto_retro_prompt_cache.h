#pragma once
#include <cstdint>
#include <string_view>
#include "wii_guide_pad.h"

namespace full_auto::prompt_cache {
// Tied to the SDL revision bundled by ReXGlue 0.15. SDL's Wii driver
// writes SDL_hidapi_nintendo.h's Wii extension kind to GUID byte 15.
// Unknown extensions and virtual devices must not select a Wii preset.
constexpr std::string_view WiiStartupPreset(std::uint16_t vendor,std::uint16_t product,
    unsigned driver,unsigned extension,bool virtual_device) noexcept {
  if (!wii::PinnedRemoteGuide(vendor,product,driver,extension,virtual_device)) return {};
  return extension==129 ? "wiinunchuk" : "wii";
}
// The same pinned SDL GameCube driver reports this joystick identity
// only for supported USB adapters; wired and WaveBird share the artwork.
constexpr std::string_view GameCubeStartupPreset(std::uint16_t vendor,std::uint16_t product,
    unsigned driver,std::string_view driver_name,bool virtual_device,bool known_connection) noexcept {
  const bool adapter=(vendor==0x057e&&product==0x0337)||
      (vendor==0x0079&&(product==0x1843||product==0x1844||product==0x1846));
  return adapter&&driver=='h'&&driver_name=="Nintendo GameCube Controller"&&
      !virtual_device&&known_connection ? std::string_view("gamecube") : std::string_view{};
}
constexpr bool PadIntent(bool present,std::uint64_t current,std::uint64_t previous,
                         bool changed_owner) noexcept {
  return present&&((current&~previous)||(current&&changed_owner));
}
}
