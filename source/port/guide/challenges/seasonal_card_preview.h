#pragma once
#include "recomp_season.h"
#include "full_auto_reward_preview_model.h"
#include <optional>
#include <string_view>
namespace full_auto::challenge_preview {
using recomp::season::Date;
using recomp::season::Hemisphere;
using recomp::season::Period;
using recomp::season::Season;
using reward_preview::Asset;
inline constexpr std::string_view LiveryId(Season season) {
  switch (season) {
    case Season::spring: return "spring-after-rain-livery";
    case Season::summer: return "summer-heatwave-livery";
    case Season::fall: return "autumn-ember-livery";
    case Season::winter: return "winter-champion-livery";
  }
  return {};
}
struct Card {
  Period period;
  Asset preview;
};
inline constexpr std::optional<Card> SeasonalCard(Date date, Hemisphere hemisphere) {
  if (hemisphere != Hemisphere::north && hemisphere != Hemisphere::south) return {};
  const auto period = recomp::season::On(date, hemisphere);
  if (!period) return {};
  const auto id = LiveryId(period->season);
  if (id.empty()) return {};
  const Asset* unique = nullptr;
  for (const auto& asset : reward_preview::kAssets) {
    if (asset.id != id) continue;
    if (unique || asset.group != "paint" ||
        asset.slot >= unsigned(reward_preview::kColumns * reward_preview::kRows)) return {};
    unique = &asset;
  }
  if (!unique) return {};
  return Card{*period, *unique};
}
}
