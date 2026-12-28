#pragma once
#include <cstdint>
namespace full_auto::wii {
struct GuideFace {bool select{},back{},options{};};
constexpr bool PinnedRemoteGuide(std::uint16_t vendor,std::uint16_t product,
                                 unsigned driver,unsigned extension,bool virtual_device)noexcept{
  return !virtual_device&&vendor==0x057e&&(product==0x0306||product==0x0330)&&
    driver=='h'&&(extension==128||extension==129);
}
constexpr GuideFace GuideFaceFromSdl(bool pinned,bool south,bool east,bool west,
                                    bool owns_exact_ir_confirm=false)noexcept{
  // The pinned Wii HIDAPI driver maps physical A to SDL East and B to South.
  // Never change the positional layout of other gamepads or non-Wii extensions.
  return pinned?GuideFace{east&&!owns_exact_ir_confirm,south,west}:GuideFace{south,east,west};
}
}
