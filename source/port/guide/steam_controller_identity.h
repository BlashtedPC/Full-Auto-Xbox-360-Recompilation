#pragma once
#include <cstdint>
namespace recomp::steam_pad {
enum class Family { none, original, triton };
constexpr Family Identify(std::uint16_t vendor, std::uint16_t product) noexcept {
  if (vendor != 0x28de) return Family::none;
  // Keep Steam Deck 0x1205 and Steam Input virtual 0x11ff out of the physical-device path.
  switch(product) {
    case 0x1101: case 0x1102: case 0x1105: case 0x1106: case 0x1142: return Family::original;
    case 0x1302: case 0x1303: case 0x1304: case 0x1305: return Family::triton;
    default: return Family::none;
  }
}
}
