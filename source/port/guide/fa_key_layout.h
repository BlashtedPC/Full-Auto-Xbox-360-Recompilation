// Key names as printed on the player's own keyboard. Bindings are stored by position (US names), so the
// controls stay where they are on every layout; only what the player reads and types is translated.
#pragma once

#include <SDL3/SDL_keyboard.h>

#include <cctype>
#include <string>
#include <string_view>

#include "lang/guide_shape.h"

namespace uno::keys {

struct Position { const char* name; SDL_Scancode code; char us; };
inline constexpr Position kPositions[] = {
    {"Backtick", SDL_SCANCODE_GRAVE, '`'},       {"Minus", SDL_SCANCODE_MINUS, '-'},
    {"Plus", SDL_SCANCODE_EQUALS, '='},          {"Comma", SDL_SCANCODE_COMMA, ','},
    {"Period", SDL_SCANCODE_PERIOD, '.'},        {"Semicolon", SDL_SCANCODE_SEMICOLON, ';'},
    {"Slash", SDL_SCANCODE_SLASH, '/'},          {"Backslash", SDL_SCANCODE_BACKSLASH, '\\'},
    {"LBracket", SDL_SCANCODE_LEFTBRACKET, '['}, {"RBracket", SDL_SCANCODE_RIGHTBRACKET, ']'},
    {"Quote", SDL_SCANCODE_APOSTROPHE, '\''}};

// The character the current layout types at a position, or 0 when it is not one the Guide's font shows
// (scripts past Cyrillic) or would read as a separator in a binding.
inline char32_t Typed(SDL_Scancode code) {
  const SDL_Keycode key = SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false);
  if (key <= ' ' || key == ',' || key == '+' || key == 0x7F || key >= 0x530) return 0;
  return char32_t(key);
}

inline std::string Printed(char32_t c) {
  std::string out;
  guide_lang::Encode(c, out);
  return guide_lang::Capitals(out, false);
}

// One key name, such as "U" or "Semicolon", as this keyboard shows it.
inline std::string LocalName(std::string_view name) {
  if (name.size() == 1 && std::isalpha(static_cast<unsigned char>(name[0]))) {
    const int letter = std::toupper(static_cast<unsigned char>(name[0])) - 'A';
    const char32_t c = Typed(SDL_Scancode(SDL_SCANCODE_A + letter));
    return c ? Printed(c) : std::string(name);
  }
  for (const Position& position : kPositions)
    if (name == position.name) {
      const char32_t c = Typed(position.code);
      return c && c != char32_t(position.us) ? Printed(c) : std::string(name);
    }
  return std::string(name);
}

// The binding name for what the player typed.
inline std::string StoredName(std::string_view typed) {
  const std::string wanted = guide_lang::Capitals(typed, false);
  for (char letter = 'A'; letter <= 'Z'; ++letter) {
    const std::string name(1, letter);
    if (guide_lang::Capitals(LocalName(name), false) == wanted) return name;
  }
  for (const Position& position : kPositions)
    if (guide_lang::Capitals(LocalName(position.name), false) == wanted) return position.name;
  return std::string(typed);
}

// Every key in a binding such as "R,Backspace" or "Ctrl+U".
template <typename Convert>
std::string EachKey(std::string_view binding, Convert convert) {
  std::string out;
  for (size_t at = 0;;) {
    const size_t end = binding.find_first_of(",+", at);
    out += convert(binding.substr(at, end == std::string_view::npos ? end : end - at));
    if (end == std::string_view::npos) return out;
    out += binding[end];
    at = end + 1;
  }
}

inline std::string ToLayout(std::string_view binding) {
  return EachKey(binding, [](std::string_view key) { return LocalName(key); });
}
inline std::string FromLayout(std::string_view typed) {
  return EachKey(typed, [](std::string_view key) { return StoredName(key); });
}

// Settings whose value names keys.
inline bool IsKeySetting(std::string_view setting) {
  return setting.starts_with("hid.keybind_") || setting == "uno.guide_key" || setting == "uno.push_to_talk_key" ||
         setting == "uno.lobby_start_key";
}

}  // namespace uno::keys
