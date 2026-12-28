#pragma once
#include "attested_motion_lane.host.h"

namespace full_auto::sdl_origin {
// Copy only attested device identifiers from the same synchronous SDK read.
// The borrowed SDK provider pointer must not be stored by the app.
struct WiiOwnerObservation {
  std::uint64_t topology{},source_revision{},pad{},connection{},at{};
  std::uint32_t source{},instance{};
  bool stock_axis{};
  friend bool operator==(const WiiOwnerObservation&,const WiiOwnerObservation&)=default;
};
inline std::optional<WiiOwnerObservation> ObserveWiiOwner(
    const full_auto::input_owner::wire::NativeReadV2& read,const OriginV1& exact,
    std::uint64_t now) noexcept {
  using namespace full_auto::input_owner::wire;
  const auto& p=read.snapshot;
  constexpr unsigned required=Focused|Eligible;
  constexpr unsigned forbidden=Blocked|Keyboard|Synthetic;
  if(!now||read.bytes!=sizeof(read)||read.version!=kVersion2||!read.source_identity||
     p.bytes!=sizeof(p)||p.version!=kVersion||p.user||p.physical_count!=1||
     (p.flags&(required|forbidden))!=required||!p.topology||!p.source_revision||!p.pad||
     exact.bytes!=sizeof(exact)||exact.version!=kSchema||exact.pad!=p.pad||
     !exact.connection||!exact.instance||exact.vendor!=0x057e||
     (exact.product!=0x0306&&exact.product!=0x0330)||
     (exact.capabilities&(Motion|kWiiScopeMask|HasVirtualTransport))!=(Motion|WiiBare))return {};
  return WiiOwnerObservation{p.topology,p.source_revision,p.pad,exact.connection,now,p.source,exact.instance,p.x!=0};
}
struct WiiRaceAuthority {
  std::uint64_t title{},run{},profile{},revision{},topology{},source_revision{};
  std::uint32_t source{};
  bool focused{},solo_offline{},guide_hidden{};
};
// Revision is allocated by the host, monotonically for each route/rearm.
// A copied pre-pause sample or a different source cannot regain steering.
inline std::optional<MotionGrant> ScopedWiiMotionGrant(WiiRaceAuthority race,WiiOwnerObservation seen,
                                                       std::uint64_t now) noexcept {
  if(!race.title||!race.run||!race.profile||!race.revision||!race.focused||!race.solo_offline||
     !race.guide_hidden||!race.topology||!race.source_revision||
     race.topology!=seen.topology||race.source_revision!=seen.source_revision||
     race.source!=seen.source||!seen.at||seen.at>now||now-seen.at>60||
     !seen.pad||!seen.connection||!seen.instance)return {};
  return MotionGrant{seen.pad,seen.connection,race.title,race.revision,seen.instance};
}
}
