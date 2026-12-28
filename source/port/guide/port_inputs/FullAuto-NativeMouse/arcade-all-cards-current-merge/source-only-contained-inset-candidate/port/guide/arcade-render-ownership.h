#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace full_auto::submenu {
// The constructor at 0x820FD858 supplies this tuple only from the observed
// 0x820FDA6C callsite, not from a cached field address or an XUI name alone.
struct ArcadeBinding {
  uint32_t receiver{}, root_handle{}, cards_root_handle{}, back_handle{}, point_handle{};
};
struct ArcadeElements {
  uint32_t root{}, cards_root{}, back{}, point{}; // Fresh registry-resolved element addresses.
};
inline bool HasAncestor(std::span<const uint32_t> path, uint32_t node) {
  if (!node || path.empty() || path.size()>24) return false;
  for (auto p=path.begin();p!=path.end();++p) {
    if (!*p) return false;
    for (auto q=path.begin();q!=p;++q) if (*p==*q) return false;
  }
  for (const auto i:path) if (i==node) return true;
  return false;
}
enum class ArcadeVisual { kBack, kPointToPoint };
inline std::optional<ArcadeVisual> MatchArcadeVisual(
    const ArcadeBinding& constructed, const ArcadeBinding& current,
    const ArcadeElements& live, std::span<const uint32_t> ancestry) {
  if (!constructed.receiver || constructed.receiver!=current.receiver ||
      !constructed.root_handle || constructed.root_handle!=current.root_handle ||
      !constructed.cards_root_handle || constructed.cards_root_handle!=current.cards_root_handle ||
      !constructed.back_handle || constructed.back_handle!=current.back_handle ||
      !constructed.point_handle || constructed.point_handle!=current.point_handle ||
      !live.root || !live.cards_root || !live.back || !live.point ||
      live.root==live.cards_root || live.root==live.point || live.root==live.back ||
      live.cards_root==live.back || live.cards_root==live.point || live.back==live.point ||
      !HasAncestor(ancestry,live.root)) return {};
  bool cards=false, back=false, point=false;
  for (auto ancestor:ancestry) {
    if (ancestor==live.root) {
      if (back && !cards && !point) return ArcadeVisual::kBack;
      if (!back && cards && point) return ArcadeVisual::kPointToPoint;
      return {};
    }
    if (ancestor==live.cards_root) { if (!point) return {}; cards=true; }
    if (ancestor==live.back) back=true;
    if (ancestor==live.point) point=true;
  }
  return {};
}
}
