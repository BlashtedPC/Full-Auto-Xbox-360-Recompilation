// Blocks slurs and curse words in NEW gamertags only. Never applied to messages or sign-in.
#pragma once
#include <cctype>
#include <string>
#include <string_view>

namespace rexglue_guide::names {
namespace detail {
inline char Fold(char c) {
  switch (c) {
    case '0': return 'o';  case '1': return 'i';  case '3': return 'e';  case '4': return 'a';
    case '5': return 's';  case '7': return 't';  case '8': return 'b';  case '9': return 'g';
    default: return char(std::tolower(static_cast<unsigned char>(c)));
  }
}
// True when `text` holds `word` starting at `at`; stretched letters ("fuuuck") still count,
// but a doubled letter in the word must be doubled in the text ("Nigeria" is fine).
inline size_t MatchAt(std::string_view text, size_t at, std::string_view word) {
  for (size_t w = 0; w < word.size();) {
    const char c = word[w];
    size_t need = 0, have = 0;
    while (w < word.size() && word[w] == c) ++w, ++need;
    while (at < text.size() && text[at] == c) ++at, ++have;
    if (have < need) return std::string_view::npos;
  }
  return at;
}
inline constexpr std::string_view kAnywhere[] = {
    "nigger", "nigga", "niglet", "faggot", "retard", "kike", "chink", "wetback", "beaner", "tranny",
    "kkk", "hitler", "nazi", "rapist", "paedophile", "pedophile", "molest", "fuck", "fuk", "phuck",
    "shit", "cunt", "bitch", "whore", "slut", "asshole", "arsehole", "pussy", "penis", "vagina",
    "porn", "jizz", "bastard", "twat", "wank", "dildo", "blowjob", "cocksuck", "dickhead"};
// Also parts of ordinary words (Peacock, Dickson, grape, torpedo): only blocked on their own.
inline constexpr std::string_view kWholeWord[] = {
    "ass", "arse", "cock", "dick", "cum", "tit", "tits", "fag", "fags", "spic", "gook", "coon",
    "rape", "pedo", "paedo", "piss", "prick", "anal", "sex", "damn", "hoe", "dyke", "homo"};
inline bool IsWholeWord(std::string_view token) {
  for (const auto word : kWholeWord) {
    const size_t end = MatchAt(token, 0, word);
    if (end == token.size()) return true;
    if (end != std::string_view::npos && end + 1 == token.size() && token.back() == 's') return true;
  }
  return false;
}
}  // namespace detail

inline bool IsProhibitedGamertag(std::string_view name) {
  std::string joined;
  for (const char c : name)
    if (std::isalnum(static_cast<unsigned char>(c))) joined += detail::Fold(c);
  for (const auto word : detail::kAnywhere)
    for (size_t at = 0; at < joined.size(); ++at)
      if (detail::MatchAt(joined, at, word) != std::string_view::npos) return true;
  if (detail::IsWholeWord(joined)) return true;
  // Words: split at spaces and camelCase, then once more at digits ("Big Ass", "BigAss", "Ass69", "a55").
  for (const bool split_digits : {false, true}) {
    std::string token;
    char last = ' ';
    for (const char c : name) {
      const auto u = static_cast<unsigned char>(c), l = static_cast<unsigned char>(last);
      const bool gap = !std::isalnum(u) || (split_digits && std::isdigit(u));
      if (gap || (std::isupper(u) && std::islower(l))) {
        if (detail::IsWholeWord(token)) return true;
        token.clear();
      }
      if (!gap) token += detail::Fold(c);
      last = c;
    }
    if (detail::IsWholeWord(token)) return true;
  }
  return false;
}
// One player the server owner can't be reached about: left off leaderboards and
// shown as blocked elsewhere. Exact name only.
inline bool IsBlockedPlayer(std::string_view name) {
  constexpr std::string_view blocked = "niggerhater69";
  size_t n = 0;
  for (const char c : name) {
    if (c == ' ') continue;
    if (n == blocked.size() || std::tolower(static_cast<unsigned char>(c)) != blocked[n]) return false;
    ++n;
  }
  return n == blocked.size();
}
inline constexpr const char* kBlockedName = "Offensive Gamertag Blocked";
inline constexpr const char* kBlockedShortName = "Blocked Name";  // the game shows 15 characters
// Free text such as a motto: word by word, so two innocent words can't join into
// a bad one. Letters spaced out one at a time are read together.
inline bool IsProhibitedText(std::string_view text) {
  std::string word, spaced;
  for (size_t i = 0; i <= text.size(); ++i) {
    if (i < text.size() && std::isalnum(static_cast<unsigned char>(text[i]))) {
      word += text[i];
      continue;
    }
    if (word.size() == 1) {
      spaced += word;
    } else if (!word.empty()) {
      if (IsProhibitedGamertag(word) || (spaced.size() > 1 && IsProhibitedGamertag(spaced))) return true;
      spaced.clear();
    }
    word.clear();
  }
  return spaced.size() > 1 && IsProhibitedGamertag(spaced);
}
}  // namespace rexglue_guide::names
