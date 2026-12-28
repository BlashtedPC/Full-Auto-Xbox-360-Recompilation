#pragma once

#include <cstdint>
#include <optional>

namespace full_auto::xma {
constexpr std::optional<std::uint32_t> NextBufferIndex(
    std::uint32_t absolute_index, std::uint32_t current_count, std::uint32_t next_count) {
  if (absolute_index < current_count) return std::nullopt;
  const auto local = absolute_index - current_count;
  return local < next_count ? std::optional{local} : std::nullopt;
}

constexpr std::optional<std::uint32_t> ResumeBitOffset(
    std::uint32_t packet, std::uint32_t start_in_packet, bool has_frame_start,
    std::uint32_t reserved = 1) {
  constexpr std::uint32_t bits = 16384;
  if (!has_frame_start || !reserved || packet > 4094 ||
      start_in_packet < 32 || start_in_packet > bits-15) return std::nullopt;
  return packet * bits + start_in_packet;
}
}
