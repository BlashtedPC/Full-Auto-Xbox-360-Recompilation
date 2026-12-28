#pragma once
#include <array>
#include <cstdint>

namespace full_auto::sdl_origin {
// In-process only. The Bluetooth serial is used solely for protected local
// preference lookup; it must never reach the Guide, game network, or logs.
inline constexpr std::uint32_t kWiiIdentityVersion=1;
struct WiiIdentityAccess {
  std::uint32_t bytes{},version{};
  std::uint64_t pad{},connection{};
  std::uint32_t instance{},reserved{};
  std::uint16_t vendor{},product{};
  std::uint8_t serial_bytes{};
  std::array<char,96> serial{};
};
}
