#pragma once
#include "seasonal_card_preview.h"
#include "award_schedule.h"
namespace full_auto::challenge_preview {
struct WeekendCard {
  weekend::Event event;
  award_schedule::Award award;
  Asset art;
};
inline std::optional<Asset> ResolveAward(const award_schedule::Award& award){
  if(award.id.empty())return {};
  const auto expected=award.kind==award_schedule::Kind::Livery?"paint":
      award.kind==award_schedule::Kind::Decal?"decals":
      award.kind==award_schedule::Kind::Plate?"plates":"nameplates";
  const Asset* hit=nullptr;
  for(const auto& a:reward_preview::kAssets) {
    if(a.id!=award.id)continue;
    if(hit||a.group!=expected||
       a.slot>=unsigned(reward_preview::kColumns*reward_preview::kRows))return {};
    hit=&a;
  }
  if(!hit)return {};
  return *hit;
}
inline std::optional<WeekendCard> CanonicalWeekend(Date date,unsigned hour,unsigned minute) {
  auto event=weekend::At(date,hour,minute);
  if(!event||!event->challenge||!event->challenge->target||event->challenge->text.empty())return {};
  auto award=award_schedule::Weekend(*event);
  if(!award)return {};
  auto artwork=ResolveAward(*award);
  if(!artwork)return {};
  return WeekendCard{*event,*award,*artwork};
}
inline std::optional<Card> CanonicalSeason(Date date,Hemisphere hemisphere) {
  const auto reference=SeasonalCard(date,hemisphere);
  if(!reference)return {};
  const auto award=award_schedule::Season(reference->period);
  auto art=ResolveAward(award);
  if(!art||reference->preview.id!=award.id)return {};
  return Card{reference->period,*art};
}
}
