#pragma once
#include "native_paddle_feed.h"
#include "../FullAuto-InputOwnerBridge/sdl-exact-origin/full_auto_sdl_origin.h"

namespace full_auto::driving {
struct AttestedRacePermit {
  std::uint64_t title{},race{},profile{};
  bool current_local_car{},solid_native_race{},offline{},focused{},guide_or_modal{},enabled{};
  constexpr bool Ready()const noexcept {
    return title&&race&&profile&&current_local_car&&solid_native_race&&offline&&
           focused&&!guide_or_modal&&enabled;
  }
};

class WheelPaddleLease {
  using CoreRow=full_auto::input_owner::wire::NativeReadV2;
  using Describe=full_auto::sdl_origin::DescribeOriginV1;
 public:
  // Core lane: immediate live driver descriptor only; the borrowed driver
  // identity never survives this synchronous callback. No stock input edits.
  bool OnPremerge(const CoreRow& row,Describe describe,std::uint64_t now,
      AttestedPaddleOrigin* observation=nullptr,
      full_auto::sdl_origin::OriginV1* exact_read=nullptr)noexcept{
    if(observation)*observation={};
    if(exact_read)*exact_read={};
    using namespace full_auto::input_owner::wire;
    using namespace full_auto::sdl_origin;
    if(!describe||!now||row.bytes!=sizeof(row)||row.version!=kVersion2||
       row.snapshot.bytes!=sizeof(row.snapshot)||row.snapshot.version!=kVersion||
       row.snapshot.user!=0)return false;
    const auto& s=row.snapshot;
    OriginV1 actual{sizeof(OriginV1),kSchema};
    const bool live_read=row.source_identity&&s.pad&&
        describe(row.source_identity,s.pad,&actual)&&actual.bytes==sizeof(actual)&&
        actual.version==kSchema&&actual.pad==s.pad&&actual.connection&&actual.instance;
    if(live_read&&exact_read)*exact_read=actual;
    const bool origin_ok=live_read&&(actual.capabilities&Wheel)&&!(actual.capabilities&HasVirtualTransport);
    const auto flags=Focused|Eligible;
    const bool owns=origin_ok&&s.physical_count==1&&s.topology&&s.source_revision&&
        (s.flags&flags)==flags&&!(s.flags&(Blocked|Keyboard|Synthetic));
    if(owns&&observation)*observation={actual.instance,actual.connection,false};
    if(owns)(void)hints_.Store({s.pad,s.topology,s.source_revision,s.source,actual.instance,actual.connection,now});
    else (void)hints_.Store({});
    feed_.Observe(s,now,owns?AttestedPaddleOrigin{actual.instance,actual.connection,false}:AttestedPaddleOrigin{});
    return false;
  }

  // The title UI/lifecycle lane owns grants. A current stock race may
  // nominate one resolved physical wheel, never a guessed vendor/product.
  std::optional<NativePaddleGrant> Publish(AttestedRacePermit scene,
      std::uint16_t up,std::uint16_t down,std::uint64_t now)noexcept {
    const auto row=hints_.Read();
    if(!scene.Ready()||!row||!(*row)[6]||now<(*row)[6]||now-(*row)[6]>60){
      Invalidate();return {};
    }
    const auto& h=*row;
    NativePaddleGrant g{next_,scene.title,scene.race,scene.profile,h[0],h[1],h[2],h[3],h[4],h[5],up,down};
    if(bound_&&g==bound_)return bound_;
    Invalidate();
    if(next_==UINT64_MAX)return {};
    g.control_epoch=++next_;
    if(!feed_.Grant(g))return {};
    bound_=g;return bound_;
  }

  void Invalidate()noexcept {
    if(bound_){(void)feed_.Retire(bound_->control_epoch);bound_.reset();}
  }

  // Native stock drivetrain lane validates its matching body, local user,
  // title/runtime, active race and focus before consulting this sample.
  std::optional<PaddleSnapshot> Sample(NativePaddleGrant active,std::uint64_t now)const noexcept {
    return feed_.Sample(active,now);
  }
 private:
  FixedHandoff<7> hints_;
  NativePaddleFeed feed_;
  std::optional<NativePaddleGrant> bound_; // lifecycle lane only
  std::uint64_t next_{};
};
}
