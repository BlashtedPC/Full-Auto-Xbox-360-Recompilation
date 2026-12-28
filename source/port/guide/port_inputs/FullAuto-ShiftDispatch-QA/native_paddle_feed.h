#pragma once
#include "scoped_paddle_to_stock.h"
#include "../FullAuto-InputOwnerBridge/wire-runtime/driver-origin-v2/owned_input_api.h"
#include <array>
#include <atomic>
#include <limits>

namespace full_auto::driving {
struct NativePaddleGrant {
  std::uint64_t control_epoch{}, title_epoch{}, race_epoch{}, profile{};
  std::uint64_t pad{}, topology{}, revision{}, station{}, instance{}, connection{};
  std::uint16_t up{},down{};
  constexpr bool Ready()const {
    const auto one=[](std::uint16_t n){return n && !(n&(n-1));};
    return control_epoch&&title_epoch&&race_epoch&&profile&&pad&&topology&&revision&&instance&&connection&&
        station<=std::numeric_limits<std::uint32_t>::max()&&one(up)&&one(down)&&up!=down&&
        !((up|down)&~(rex::hid::kPadLeftShoulder|rex::hid::kPadRightShoulder));
  }
  friend constexpr bool operator==(const NativePaddleGrant&,const NativePaddleGrant&)=default;
};

template<std::size_t N>
class FixedHandoff {
  static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
  using Payload=std::array<std::uint64_t,N>;
 public:
  bool Store(const Payload& data) noexcept {
    auto saved=sequence_.load();
    if((saved&1)||saved>UINT64_MAX-2||!sequence_.compare_exchange_strong(saved,saved+1))return false;
    for(std::size_t i=0;i<N;++i)fields_[i].store(data[i]);
    sequence_.store(saved+2);
    return true;
  }
  std::optional<Payload> Read()const noexcept {
    const auto before=sequence_.load();
    if(!before||(before&1))return {};
    Payload copy{};
    for(std::size_t i=0;i<N;++i)copy[i]=fields_[i].load();
    if(sequence_.load()!=before)return {};
    return copy;
  }
 private:
  std::atomic<std::uint64_t> sequence_{};
  std::array<std::atomic<std::uint64_t>,N> fields_{};
};

struct AttestedPaddleOrigin {
  std::uint64_t instance{},connection{};
  bool virtual_transport{};
};
class NativePaddleFeed {
  using Readback=full_auto::input_owner::wire::NativeReadV1;
  using Permit=std::array<std::uint64_t,12>;
 public:
  // Sole producer: app lifecycle lane after exact physical driver-origin and
  // title scene admission. It must retire on pause, Guide, focus or owner loss.
  // No release assumes native PadInfo/Vid/Pid is sufficient for this grant.
  bool Grant(NativePaddleGrant g) noexcept {
    if(!g.Ready()||g.control_epoch<=app_epoch_)return false;
    if(!grant_.Store(Encode(g)))return false;
    app_epoch_=g.control_epoch;
    return true;
  }
  bool Retire(std::uint64_t exact_epoch) noexcept {
    if(!exact_epoch||exact_epoch!=app_epoch_)return false;
    return grant_.Store({});
  }

  // Sole producer: pinned pre-merge SDK input callback, serialized there;
  // observation only. No SDK re-entry, I/O, title lock, or pad edits.
  void Observe(const Readback& packet,std::uint64_t monotone_ms,AttestedPaddleOrigin origin,
               bool permit_virtual_for_fixture=false) noexcept {
    using namespace full_auto::input_owner::wire;
    const auto granted=grant_.Read();
    if(!granted||!(*granted)[0]||packet.bytes!=sizeof(packet)||packet.version!=kVersion||
       packet.user!=0)return;
    // A different current route for the same user invalidates the old sample
    // immediately; traffic for a different local seat does not belong here.
    if(packet.source!=(*granted)[7]||packet.pad!=(*granted)[4]||
       packet.topology!=(*granted)[5]||packet.source_revision!=(*granted)[6]||
       origin.instance!=(*granted)[8]||origin.connection!=(*granted)[9]||
       (origin.virtual_transport&&!permit_virtual_for_fixture)){
      (void)latest_.Store({(*granted)[0],0,0,0});
      return;
    }
    const auto mask=Focused|Eligible;
    if((packet.flags&mask)!=mask||(packet.flags&(Blocked|Keyboard|Synthetic))||
       packet.physical_count!=1||!monotone_ms) {
      (void)latest_.Store({(*granted)[0],0,0,0});
      return;
    }
    if(observe_seq_==UINT64_MAX)return;
    const auto bits=std::uint64_t((packet.held&(*granted)[10])!=0)|
                    (std::uint64_t((packet.held&(*granted)[11])!=0)<<1);
    (void)latest_.Store({(*granted)[0],++observe_seq_,monotone_ms,bits});
  }

  // Stock reader receives no authority from the event alone. App scope and
  // exact original local race must both match the currently published grant.
  std::optional<PaddleSnapshot> Sample(NativePaddleGrant expected,std::uint64_t now)const noexcept {
    if(!expected.Ready())return {};
    const auto g=grant_.Read();
    const auto s=latest_.Read();
    if(!g||!s||*g!=Encode(expected)||(*s)[0]!=expected.control_epoch||!(*s)[1]||
       !(*s)[2]||(*s)[2]>now||now-(*s)[2]>PaddleButtons::kFreshMs||
       grant_.Read()!=g)return {};
    return PaddleSnapshot{expected.instance,expected.connection,(*s)[1],(*s)[2],(*s)[3],true};
  }
  static PaddleBinding BindingFor(NativePaddleGrant expected)noexcept {
    return {expected.instance,expected.connection,expected.control_epoch,0,1};
  }
 private:
  static constexpr Permit Encode(NativePaddleGrant g) noexcept {
    return {g.control_epoch,g.title_epoch,g.race_epoch,g.profile,g.pad,g.topology,
            g.revision,g.station,g.instance,g.connection,g.up,g.down};
  }
  FixedHandoff<12> grant_;
  FixedHandoff<4> latest_;
  std::uint64_t app_epoch_{};  // app writer only
  std::uint64_t observe_seq_{}; // serialized input writer only
};
}
