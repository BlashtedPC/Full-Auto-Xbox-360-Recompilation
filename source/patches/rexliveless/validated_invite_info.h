#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace rexglue_guide::sessions {
inline int InviteHexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}
inline bool ValidInviteSessionId(std::string_view id) {
  if (id.size() != 16) return false;
  bool nonzero = false;
  for (const auto c : id) {
    const int d = InviteHexDigit(c);
    if (d < 0) return false;
    nonzero |= d != 0;
  }
  return nonzero;
}
inline std::optional<std::array<uint8_t, 60>> DecodeInviteSessionInfo(
    std::string_view expected_session, std::string_view info) {
  if (!ValidInviteSessionId(expected_session) || info.size() != 120) return {};
  std::array<uint8_t, 60> out{};
  for (size_t i = 0; i < out.size(); ++i) {
    const int hi = InviteHexDigit(info[2 * i]), lo = InviteHexDigit(info[2 * i + 1]);
    if (hi < 0 || lo < 0) return {};
    if (i < 8 && (hi != InviteHexDigit(expected_session[2 * i]) ||
                  lo != InviteHexDigit(expected_session[2 * i + 1]))) return {};
    out[i] = static_cast<uint8_t>((hi << 4) | lo);
  }
  return out;
}
}
