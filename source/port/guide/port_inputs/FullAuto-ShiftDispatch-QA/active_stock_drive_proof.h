#pragma once
#include "native_paddle_feed.h"

namespace full_auto::driving {
struct ExactLocalRace {
  std::uint64_t runtime{},profile{},authority{},attempt{};
  std::uint32_t native_round{},native_primary_pack{};
  constexpr bool Ready()const noexcept {
    return runtime&&profile&&authority&&attempt&&native_round&&native_primary_pack;
  }
  friend constexpr bool operator==(const ExactLocalRace&,const ExactLocalRace&)=default;
};
struct StockDriveContext {
  ExactLocalRace expected;
  std::uint32_t drivetrain{}, original_stack{};
  std::uint64_t now{};
  bool original_local_input{},offline{},race_active{},paused{},invalid_lifecycle{};
};
class StockDriveProof {
  using RaceRow=std::array<std::uint64_t,6>;
  using HudRow=std::array<std::uint64_t,8>;
 public:
  // Sole writer: original game start call and independently selected SDK
  // profile. The attempt must be issued by lifetime-owned native start logic.
  bool Start(ExactLocalRace scope)noexcept {
    if(!scope.Ready()||scope.runtime<=retired_.load()||start_lane_.test_and_set())return false;
    struct Unlock{std::atomic_flag& lane;~Unlock(){lane.clear();}} held{start_lane_};
    if(scope.runtime<=retired_.load()||scope.attempt<=last_start_)return false;
    if(!race_.Store(Pack(scope)))return false;
    last_start_=scope.attempt;
    return true;
  }
  // Sole writer: stock-selected local HUD's original drivetrain getter. Never
  // call from an unrelated car HUD or assume a matching raw pointer alone.
  bool PublishHud(ExactLocalRace scope,std::uint32_t stock_drivetrain,std::uint64_t now,
                  bool local_pack_getter_matched)noexcept {
    if(!scope.Ready()||!stock_drivetrain||!now||!local_pack_getter_matched||
       scope.runtime<=retired_.load())return false;
    const auto current=race_.Read();
    if(!current||*current!=Pack(scope))return false;
    return hud_.Store({scope.runtime,scope.profile,scope.authority,scope.attempt,
                scope.native_round,scope.native_primary_pack,stock_drivetrain,now});
  }
  // No writer threads use this native stock/read-only route to alter gear.
  bool MatchesLive(StockDriveContext check)const noexcept {
    if(!CurrentRace(check.expected)||!check.original_stack||!check.drivetrain||!check.now||
       !check.original_local_input||!check.offline||!check.race_active||check.paused||
       check.invalid_lifecycle)return false;
    const auto h=hud_.Read();
    if(!h||(*h)[0]!=check.expected.runtime||(*h)[1]!=check.expected.profile||
       (*h)[2]!=check.expected.authority||(*h)[3]!=check.expected.attempt||
       (*h)[4]!=check.expected.native_round||(*h)[5]!=check.expected.native_primary_pack||
       (*h)[6]!=check.drivetrain||!(*h)[7]||(*h)[7]>check.now||
       check.now-(*h)[7]>120)return false;
    return CurrentRace(check.expected);
  }
  // Same verified solo HUD getter used by native wheel proof. Expose only a bool.
  bool HasFreshSoloHud(ExactLocalRace scope,std::uint64_t now)const noexcept {
    if(!now||!CurrentRace(scope))return false;
    const auto h=hud_.Read();
    return h&&(*h)[0]==scope.runtime&&(*h)[1]==scope.profile&&
      (*h)[2]==scope.authority&&(*h)[3]==scope.attempt&&
      (*h)[4]==scope.native_round&&(*h)[5]==scope.native_primary_pack&&
      (*h)[6]&&(*h)[7]&&(*h)[7]<=now&&now-(*h)[7]<=120&&CurrentRace(scope);
  }
  bool CurrentRace(ExactLocalRace scope)const noexcept {
    if(!scope.Ready()||scope.runtime<=retired_.load())return false;
    const auto current=race_.Read();
    return current&&*current==Pack(scope)&&scope.runtime>retired_.load();
  }
  void RetireRuntime(std::uint64_t epoch)noexcept {
    auto old=retired_.load();
    while(old<epoch&&!retired_.compare_exchange_weak(old,epoch)){}
  }
 private:
  static constexpr RaceRow Pack(ExactLocalRace v)noexcept {
    return {v.runtime,v.profile,v.authority,v.attempt,v.native_round,v.native_primary_pack};
  }
  FixedHandoff<6> race_;
  FixedHandoff<8> hud_;
  std::atomic<std::uint64_t> retired_{};
  std::atomic_flag start_lane_{}; // serializes exact native start commits without waits
  std::uint64_t last_start_{}; // owned by start_lane_
};
}
