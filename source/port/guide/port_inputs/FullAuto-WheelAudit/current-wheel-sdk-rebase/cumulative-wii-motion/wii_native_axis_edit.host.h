#pragma once
#include "wii_steering_handoff.host.h"

namespace full_auto::sdl_origin {
// Intended for the existing sole TitleProviderV2 callback. This adapter
// edits only left-stick X; inheriting stock bytes is the SDK's responsibility.
inline std::optional<full_auto::input_owner::wire::NativeEditsV1> NativeWiiAxisEdit(
    const full_auto::input_owner::wire::NativeReadV2& read,const OriginV1& exact,
    WiiRaceAuthority active,const WiiSteeringHandoff& feed,std::uint64_t now) noexcept {
  using namespace full_auto::input_owner::wire;
  const auto observed=ObserveWiiOwner(read,exact,now);
  if(!observed)return {};
  const auto steering=feed.Read(active,*observed,now,read.snapshot.x!=0);
  if(!steering)return {};
  NativeEditsV1 out{};
  out.bytes=sizeof(out);out.axes=WheelX;out.x=*steering;
  return out;
}
}
