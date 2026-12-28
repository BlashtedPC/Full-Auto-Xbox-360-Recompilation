#pragma once
#include "native_car_prompt_bindings.h"
#include <array>
#include <string_view>

namespace full_auto::menu {
enum class BadgeFamily {stock,playstation,nintendo,steam,keyboard,unsupported};
enum class NativeFaceLabel:unsigned char {unknown,a,b,x,y};
struct NativeBadgeVariant {
  std::string_view authored_png;
  std::string_view binding_caption;
};
inline NativeBadgeVariant CarNativeBadge(BadgeFamily family,CarPromptRole role,
    const std::array<NativeFaceLabel,4>& faces,const CarPromptBindingRevision* keys) {
  const auto i=static_cast<unsigned>(role);
  if(i>=static_cast<unsigned>(CarPromptRole::count))return {};
  constexpr std::array<std::string_view,5> ps{
    "playstation_button_color_cross","playstation_button_color_circle","playstation_button_color_square",
    "playstation_trigger_r1","playstation_trigger_l1"};
  constexpr std::array<std::string_view,5> steam{
    "steam_controller_button_a","steam_controller_button_b","steam_controller_button_x",
    "steam_controller_right_bumper","steam_controller_left_bumper"};
  constexpr std::array<std::string_view,5> switch_faces{"","switch_button_a","switch_button_b","switch_button_x","switch_button_y"};
  if(family==BadgeFamily::playstation)return {ps[i],{}};
  if(family==BadgeFamily::steam)return {steam[i],{}};
  if(family==BadgeFamily::nintendo) {
    if(role==CarPromptRole::settings)return {"switch_button_r",{}};
    if(role==CarPromptRole::previous_tab)return {"switch_button_l",{}};
    // Role refers to the physical South/East/West position throughout; use
    // the selected pad's actual face label, not Xbox/XInput lettering.
    const auto b=static_cast<unsigned>(faces[i]);return {b<switch_faces.size()?switch_faces[b]:std::string_view{},{}};
  }
  if(family==BadgeFamily::keyboard&&keys&&keys->Generation())return {{},keys->Label(role)};
  return {}; // Preserve exact stock appearance where no proven replacement exists.
}
}

