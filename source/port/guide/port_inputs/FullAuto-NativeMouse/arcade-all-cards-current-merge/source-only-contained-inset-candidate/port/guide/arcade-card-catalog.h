#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace full_auto::arcade {
enum class Card { Circuit,PointToPoint,DownAndBack,LapKnockout,Rampage };
struct Rule { Card card; std::string_view name; uint32_t lookup_return; };
inline constexpr std::array rules{
  Rule{Card::Circuit, "btnCircuit", 0x820FDA08},
  Rule{Card::PointToPoint, "btnPointToPoint", 0x820FDA6C},
  Rule{Card::DownAndBack, "btnDownAndBack", 0x820FDAD0},
  Rule{Card::LapKnockout, "btnLapKnockout", 0x820FDB3C},
  Rule{Card::Rampage, "btnRampage", 0x820FDBE4},
};
struct OwnedCard {
  Card card;
  uint32_t scene{}, cards_root{}, sender{}, element{};
  uint64_t generation{};
};
inline std::optional<unsigned> NativeIndex(
    const OwnedCard& expected,const OwnedCard& live,
    std::span<const uint32_t> current, unsigned stock_index) {
  if (expected.card!=live.card || !expected.scene || expected.scene!=live.scene ||
      !expected.cards_root || expected.cards_root!=live.cards_root ||
      !expected.sender || expected.sender!=live.sender ||
      !expected.element || expected.element!=live.element ||
      !expected.generation || expected.generation!=live.generation ||
      current.empty() || current.size()>16) return {};
  std::optional<unsigned> index;
  for (unsigned i=0;i<current.size();++i) {
    if (!current[i]) return {};
    for (unsigned j=0;j<i;++j) if (current[j]==current[i]) return {};
    if (current[i]==expected.sender) index=i;
  }
  return index && *index==stock_index ? index : std::nullopt;
}
}
