#pragma once
#include "attested_wii_seat.host.h"
#include <array>
#include <atomic>
#include <bit>

namespace full_auto::sdl_origin {
// One owner-frame writer and serialized SDK pre-merge readers. Only scalar
// snapshots cross lanes; no game, SDL or directory work from the callback.
class WiiSteeringHandoff {
 public:
  bool Publish(WiiRaceAuthority s,WiiOwnerObservation o,std::int16_t axis,
               std::uint64_t captured,std::uint64_t now) noexcept {
    if(!ScopedWiiMotionGrant(s,o,now)||!captured||captured<=last_capture_||
       captured>now||now-captured>60)return false;
    if(!Store({s.title,s.run,s.profile,s.revision,o.topology,o.source_revision,o.pad,o.connection,
        o.source,o.instance,captured,std::bit_cast<std::uint16_t>(axis)}))return false;
    last_capture_=captured;
    return true;
  }
  bool Clear() noexcept{return Store({});}
  std::optional<std::int16_t> Read(WiiRaceAuthority s,WiiOwnerObservation o,
      std::uint64_t now,bool stock_axis_active)const noexcept {
    if(stock_axis_active||!ScopedWiiMotionGrant(s,o,now))return {};
    const auto before=sequence_.load();
    if(!before||(before&1))return {};
    Frame f{};
    for(std::size_t i=0;i<f.size();++i)f[i]=words_[i].load();
    if(sequence_.load()!=before)return {};
    if(f[0]!=s.title||f[1]!=s.run||f[2]!=s.profile||f[3]!=s.revision||
       f[4]!=o.topology||f[5]!=o.source_revision||f[6]!=o.pad||f[7]!=o.connection||
       f[8]!=o.source||f[9]!=o.instance||!f[10]||f[10]>now||now-f[10]>60||
       f[11]>UINT16_MAX)return {};
    return std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(f[11]));
  }
 private:
  static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
  using Frame=std::array<std::uint64_t,12>;
  bool Store(const Frame& f)noexcept{
    auto current=sequence_.load();
    if((current&1)||current>UINT64_MAX-2||!sequence_.compare_exchange_strong(current,current+1))return false;
    for(std::size_t i=0;i<f.size();++i)words_[i].store(f[i]);
    sequence_.store(current+2);return true;
  }
  std::uint64_t last_capture_{}; // owner-frame writer only; clear cannot rearm a cached pose
  std::atomic<std::uint64_t> sequence_{};
  std::array<std::atomic<std::uint64_t>,12> words_{};
};
}
