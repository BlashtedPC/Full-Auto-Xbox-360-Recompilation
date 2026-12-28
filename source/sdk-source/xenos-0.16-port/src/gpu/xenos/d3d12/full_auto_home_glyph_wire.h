#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

namespace full_auto::home_glyph {
inline constexpr std::uint32_t kSnapshotAbi=1;
struct RoleUpload {
  std::uint64_t origin_generation{},stream_generation{},upload_generation{};
  // Masked guest page metadata exactly as emitted by the original texture
  // object. The SDK must normalize physical view using its existing heap
  // rules, never treat these values as an already-normalized resident page.
  std::uint32_t guest_page{},guest_mip_page{},role{},reserved{};
  std::array<std::uint32_t,6> stock_fetch{};
};
struct Snapshot {
  std::uint32_t size{},abi{};
  std::uint64_t title_epoch{},title_session{},publication{};
  std::array<RoleUpload,2> roles{};
};
static_assert(std::is_trivially_copyable_v<Snapshot> && sizeof(Snapshot)==160);
// expected_epoch == 0 is discovery for immutable upload metadata only.
// A renderer draw requires the live nonzero Guide epoch from a separately
// authenticated typed Home V3 scope, then the same title-session/upload.
using Query=std::uint32_t(*)(std::uint32_t,std::uint64_t,Snapshot*,std::uint32_t);
}
