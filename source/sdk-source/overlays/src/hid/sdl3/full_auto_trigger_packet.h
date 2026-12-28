#pragma once
#include <array>
#include <cstdint>
namespace full_auto {
// Based on SDL testcontroller.c, 147a8ee32dbf, DS5EffectsState_t and
// CyclePS5TriggerEffect. SDL zlib license and attribution accompany the module.
// Serialized independently: enable only trigger bytes (no audio, LEDs, or rumble).
constexpr auto DualSenseTriggers(bool enabled) {
  std::array<std::uint8_t, 47> packet{};
  packet[0] = 0x04 | 0x08;
  for (const auto offset : {10, 21}) {
    packet[offset] = enabled ? 0x01 : 0x05;
    if (enabled) packet[offset + 2] = 40; // gentler than SDL's demo value 110
  }
  return packet;
}
}
