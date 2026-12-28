#pragma once
#include <cstdint>
namespace full_auto::xma1 {
constexpr bool ContradictsAdjacentContinuation(
    bool current_xma2, bool next_xma2, bool same_buffer, unsigned current_skip,
    unsigned next_skip, bool split_header, bool loop_end, std::uint32_t remaining,
    std::uint32_t frame_size, std::uint32_t next_first) noexcept {
  constexpr std::uint32_t header = 32, frame_header = 15, packet = 16384;
  if (current_xma2 || next_xma2 || !same_buffer || current_skip || next_skip ||
      split_header || loop_end || remaining < frame_header || remaining > packet-header ||
      frame_size <= remaining || frame_size >= 0x7fff ||
      next_first < header || next_first >= packet)
    return false;
  return frame_size - remaining > next_first - header;
}
}
