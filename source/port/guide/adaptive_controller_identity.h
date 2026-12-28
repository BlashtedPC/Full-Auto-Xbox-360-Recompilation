#pragma once
#include <cstdint>
namespace recomp::adaptive {
enum class Family : std::uint8_t { none, xbox_adaptive_controller, playstation_access };
constexpr Family Identify(std::uint16_t vendor,std::uint16_t product) noexcept {
  // Values from the pinned SDL 3.4.14 controller table. They identify
  // hardware families, not a guarantee that any transport is mapped.
  if (vendor==0x045e && (product==0x0b0a || product==0x0b0c || product==0x0b21))
    return Family::xbox_adaptive_controller;
  if (vendor==0x054c && product==0x0e5f) return Family::playstation_access;
  return Family::none;
}
}

