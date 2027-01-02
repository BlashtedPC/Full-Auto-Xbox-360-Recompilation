#pragma once
// The game's own Xbox Live presence: it reports which of its lines applies, and what fills the
// blanks, through XUserSetContext. Discord shows the same thing.
#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <utility>

namespace full_auto::rich {
inline constexpr std::uint32_t kPresenceMode = 0x8001;
inline std::array<std::atomic<std::uint32_t>, 16> values{};  // value + 1; 0 means never set
inline std::atomic<std::uint32_t> mode{};                    // presence mode + 1

// True when the value changed.
inline bool Set(std::uint32_t id, std::uint32_t value) {
  std::atomic<std::uint32_t>* slot = id == kPresenceMode ? &mode : id < values.size() ? &values[id] : nullptr;
  return slot && slot->exchange(value + 1) != value + 1;
}
}  // namespace full_auto::rich

namespace full_auto::rich {
// The names that fill the game's blanks, in the order the game lists them (its XDBF strings).
inline constexpr const char* kEvents[] = {"Point-to-Point", "Circuit"};
// The game's track numbers are not the order of its name list; only those seen against the screen.
inline constexpr const char* kTracks[] = {"", "Turnpike", "", "", "Gauntlet"};
inline constexpr const char* kCars[] = {"Enforcer", "Phantom", "Wraith",   "Streamline", "Demon",
                                        "Outlaw",   "Vulcan",  "TEC S2",   "Magnus",     "Opulent",
                                        "Ardent",   "Python",  "Jupiter",  "Guardian",   "Roughneck",
                                        "Hitman",   "Rampart", "Hookzilla", "Kodiak",    "Warlord"};
inline constexpr const char* kPresets[] = {"Melee",   "Tactical", "Assault",    "Hunter",      "Ravager",   "Brawler",
                                           "Buckler", "Defender", "Demolisher", "Annihilator", "Devastator"};

template <std::size_t N>
std::string Name(std::uint32_t context, const char* const (&names)[N]) {
  const auto value = values[context].load();  // value + 1
  return value && value <= N ? names[value - 1] : "";
}
inline std::string Pair(const std::string& a, const std::string& b) {
  return a.empty() ? b : b.empty() ? a : a + ", " + b;
}

// details and state for Discord: "Main Menu." or, racing, "{c6}, {c4}" and "{c1}, {c5}".
inline std::pair<std::string, std::string> Lines() {
  const auto shown = mode.load();
  if (shown == 1) return {"Main Menu.", ""};
  if (shown == 2) return {Pair(Name(6, kEvents), Name(4, kTracks)), Pair(Name(1, kCars), Name(5, kPresets))};
  return {};
}
}  // namespace full_auto::rich
