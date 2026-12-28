#pragma once
#include "recomp_season.h"
#include <string>
#include <string_view>

namespace full_auto::seasonal_display {
struct Paint {
  std::string_view name;
  std::string_view design;
};
constexpr Paint Reward(recomp::season::Season season) {
  using recomp::season::Season;
  switch(season) {
    case Season::spring:return {"After Rain","spring-after-rain-livery.svg"};
    case Season::summer:return {"Heatwave","summer-heatwave-livery.svg"};
    case Season::fall:return {"Ember Circuit","autumn-ember-livery.svg"};
    case Season::winter:return {"Winter Champion","winter-champion-livery.svg"};
  }
  return {};
}
inline std::string Title(const recomp::season::Period& period) {
  return std::string(recomp::season::Name(period.season))+" Challenge: Win 100 races";
}
}
