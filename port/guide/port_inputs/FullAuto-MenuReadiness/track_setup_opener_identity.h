#pragma once
#include <cstdint>
#include <optional>
#include <string_view>
namespace full_auto::menu {
struct TrackSetupOpener {
  std::uint32_t receiver{}, root{}, sender{};
  friend constexpr bool operator==(const TrackSetupOpener&,const TrackSetupOpener&)=default;
};
inline constexpr std::uint32_t kTrackSetupOpenLookupReturn=0x820FFED0;
inline constexpr std::uint32_t kTrackSetupOpenModeByte=0x82718DE6;
static_assert(kTrackSetupOpenModeByte==static_cast<std::uint32_t>(-2106458112-29210));
inline constexpr std::uint32_t kTrackSetupOpenField=16;
inline constexpr std::uint16_t kTrackSetupOpenKey=0x5802;
constexpr std::optional<TrackSetupOpener> TrackSetupOpenerAt(
    std::uint32_t site,std::uint32_t output,std::uint32_t observed_root,std::uint32_t observed_child,
    std::uint32_t current_root,std::uint32_t current_child,std::string_view name,
    std::optional<std::uint8_t> stock_mode) {
  if(site!=kTrackSetupOpenLookupReturn||output<=kTrackSetupOpenField||
      name!="btnX"||!observed_root||!observed_child||observed_root!=current_root||
      observed_child!=current_child||!stock_mode||*stock_mode==1)return {};
  return TrackSetupOpener{output-kTrackSetupOpenField,current_root,current_child};
}
}
