#pragma once
#include "recomp_season.h"
#include "seasonal_display.h"
#include "weekend_challenge.h"
#include <array>
#include <chrono>
#include <optional>
#include <string_view>

namespace full_auto::award_schedule {
enum class Kind { Plate,Decal,Nameplate,Livery };
struct Award {Kind kind;std::string_view id,label;};
inline constexpr std::array<Award,3> kSpecialWeekend{{
 {Kind::Nameplate,"weekend-pit-pass","Pit Pass"},
 {Kind::Nameplate,"weekend-photo-finish","Photo Finish"},
 {Kind::Nameplate,"weekend-overnight-crew","Overnight Crew"}
}};
inline constexpr std::array<Award,8> kWeekend{{
 {Kind::Plate,"weekend-warrior-plate","Weekend Warrior"},
 {Kind::Decal,"wrecking-crew-decal","Wrecking Crew"},
 {Kind::Plate,"last-lap-plate","Last Lap"},
 {Kind::Decal,"apex-hunter-decal","Apex Hunter"},
 {Kind::Plate,"night-shift-plate","Night Shift"},
 {Kind::Decal,"chain-reaction-decal","Chain Reaction"},
 {Kind::Plate,"podium-run-plate","Podium Run"},
 {Kind::Decal,"grid-regular-decal","Grid Regular"}
}};
inline constexpr std::uint32_t kTitle=0x534507D5;
constexpr auto WeekNumber(std::chrono::sys_days friday) {
 using namespace std::chrono;
 constexpr sys_days anchor=year{1970}/January/2;
 return floor<weeks>(friday-anchor).count();
}
inline std::optional<Award> Weekend(const weekend::Event& edition) {
  if(!weekend::PublishedEdition(edition))return {};
  const auto week=WeekNumber(edition.local_day);
  const auto mod=[](std::int64_t n,std::int64_t d){return (n%d+d)%d;};
  if(mod(week,5)==4) return kSpecialWeekend[mod(week/5,kSpecialWeekend.size())];
  return kWeekend[mod(week,kWeekend.size())];
}
inline Award Season(const recomp::season::Period& period) {
  const auto paint=seasonal_display::Reward(period.season);
  auto id=paint.design;
  if(id.ends_with(".svg"))id.remove_suffix(4);
  return {Kind::Livery,id,paint.name};
}
enum class Source { Weekend,Season };
struct AwardClaim {
 std::uint32_t title{};
 std::uint64_t owner{},verified_owner{};
 Source source{};
 std::int64_t epoch{};
 unsigned verified_units{};
 bool native_score_verified{},account_verified{};
};
inline bool CanEarnWeekend(const AwardClaim& claim,const weekend::Event& event) {
 return claim.account_verified && claim.native_score_verified && claim.title==kTitle &&
     claim.owner && claim.owner==claim.verified_owner && claim.source==Source::Weekend &&
     Weekend(event).has_value() && claim.epoch==WeekNumber(event.local_day) &&
     claim.verified_units>=event.challenge->target;
}
inline bool CanEarnSeason(const AwardClaim& claim,const recomp::season::Period& period) {
 return claim.account_verified && claim.native_score_verified && claim.title==kTitle &&
     claim.owner && claim.owner==claim.verified_owner && claim.source==Source::Season &&
     claim.epoch==period.Key() && claim.verified_units>=100;
}
}
