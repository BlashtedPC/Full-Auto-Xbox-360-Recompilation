#pragma once
#include "fa_key_layout.h"
#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace full_auto {
inline constexpr std::array kRacerDefaults{
    std::pair{"hid.keybind_right_trigger", "W"},
    std::pair{"hid.keybind_left_trigger", "S"},
    std::pair{"hid.keybind_lstick_left", "A,Left"},
    std::pair{"hid.keybind_lstick_right", "D,Right"},
    std::pair{"hid.keybind_lstick_up", "Up"},
    std::pair{"hid.keybind_lstick_down", "Down"},
    std::pair{"hid.keybind_a", "Return,LMB"},
    std::pair{"hid.keybind_b", "Escape,RMB"},
    std::pair{"hid.keybind_x", "Space"},
    std::pair{"hid.keybind_y", "V"},
    std::pair{"hid.keybind_left_shoulder", "Q"},
    std::pair{"hid.keybind_right_shoulder", "E"},
    // Esc pauses (native_mouse sends it as Start), so Start only needs a key nobody presses.
    std::pair{"hid.keybind_start", "Pause"},
    // Change camera. The engine's Shift+arrow D-pad chords would stop the arrows steering
    // while Shift boosts, so they are cleared.
    std::pair{"hid.keybind_dpad_up", "T,MMB"},
    std::pair{"hid.keybind_dpad_down", ""},
    std::pair{"hid.keybind_dpad_left", ""},
    std::pair{"hid.keybind_dpad_right", ""},
    std::pair{"hid.keybind_back", "Tab"},
};

inline std::string RacerKeyLabel(std::string_view value, std::string_view fallback) {
  if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
    value = value.substr(1, value.size() - 2);
  std::string text;
  while (!value.empty() && text.size() < 60) {
    auto token = value.substr(0, value.find(','));
    const auto first = token.find_first_not_of(" \t");
    if (first != std::string_view::npos) {
      token = token.substr(first, token.find_last_not_of(" \t") - first + 1);
      const std::string local = uno::keys::LocalName(token);  // as printed on the player's keyboard
      token = local;
      if (token == "Return") token = "Enter";
      if (token == "Escape") token = "Esc";
      if (!text.empty()) {
        if (text.size() + 3 >= 60) break;
        text += " / ";
      }
      text += token.substr(0, 60 - text.size());
    }
    const auto next = value.find(',');
    if (next == std::string_view::npos) break;
    value.remove_prefix(next + 1);
  }
  return text.empty() ? std::string(fallback) : text;
}
}  // namespace full_auto
