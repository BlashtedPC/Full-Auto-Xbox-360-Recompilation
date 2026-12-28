#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
namespace full_auto::menu {
inline constexpr std::size_t kAuthoredBadgeBytes=50*50*4;
inline constexpr std::uint8_t kCarAuthoredBadge1[]={
#include "playstation_button_color_cross.inc"
};
static_assert(sizeof(kCarAuthoredBadge1)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge2[]={
#include "playstation_button_color_circle.inc"
};
static_assert(sizeof(kCarAuthoredBadge2)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge3[]={
#include "playstation_button_color_square.inc"
};
static_assert(sizeof(kCarAuthoredBadge3)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge4[]={
#include "playstation_trigger_r1.inc"
};
static_assert(sizeof(kCarAuthoredBadge4)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge5[]={
#include "playstation_trigger_l1.inc"
};
static_assert(sizeof(kCarAuthoredBadge5)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge6[]={
#include "switch_button_a.inc"
};
static_assert(sizeof(kCarAuthoredBadge6)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge7[]={
#include "switch_button_b.inc"
};
static_assert(sizeof(kCarAuthoredBadge7)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge8[]={
#include "switch_button_x.inc"
};
static_assert(sizeof(kCarAuthoredBadge8)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge9[]={
#include "switch_button_y.inc"
};
static_assert(sizeof(kCarAuthoredBadge9)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge10[]={
#include "switch_button_l.inc"
};
static_assert(sizeof(kCarAuthoredBadge10)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge11[]={
#include "switch_button_r.inc"
};
static_assert(sizeof(kCarAuthoredBadge11)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge12[]={
#include "steam_controller_button_a.inc"
};
static_assert(sizeof(kCarAuthoredBadge12)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge13[]={
#include "steam_controller_button_b.inc"
};
static_assert(sizeof(kCarAuthoredBadge13)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge14[]={
#include "steam_controller_button_x.inc"
};
static_assert(sizeof(kCarAuthoredBadge14)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge15[]={
#include "steam_controller_right_bumper.inc"
};
static_assert(sizeof(kCarAuthoredBadge15)==kAuthoredBadgeBytes);
inline constexpr std::uint8_t kCarAuthoredBadge16[]={
#include "steam_controller_left_bumper.inc"
};
static_assert(sizeof(kCarAuthoredBadge16)==kAuthoredBadgeBytes);
using AuthoredBadgeView=std::span<const std::uint8_t,kAuthoredBadgeBytes>;
inline std::optional<AuthoredBadgeView> CarAuthoredBadge(unsigned id) {
 switch(id){
  case 1: return AuthoredBadgeView(kCarAuthoredBadge1);
  case 2: return AuthoredBadgeView(kCarAuthoredBadge2);
  case 3: return AuthoredBadgeView(kCarAuthoredBadge3);
  case 4: return AuthoredBadgeView(kCarAuthoredBadge4);
  case 5: return AuthoredBadgeView(kCarAuthoredBadge5);
  case 6: return AuthoredBadgeView(kCarAuthoredBadge6);
  case 7: return AuthoredBadgeView(kCarAuthoredBadge7);
  case 8: return AuthoredBadgeView(kCarAuthoredBadge8);
  case 9: return AuthoredBadgeView(kCarAuthoredBadge9);
  case 10: return AuthoredBadgeView(kCarAuthoredBadge10);
  case 11: return AuthoredBadgeView(kCarAuthoredBadge11);
  case 12: return AuthoredBadgeView(kCarAuthoredBadge12);
  case 13: return AuthoredBadgeView(kCarAuthoredBadge13);
  case 14: return AuthoredBadgeView(kCarAuthoredBadge14);
  case 15: return AuthoredBadgeView(kCarAuthoredBadge15);
  case 16: return AuthoredBadgeView(kCarAuthoredBadge16);
  default:return {};
 }
}
}
