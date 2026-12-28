#pragma once
#include <cmath>
#include <cstdint>
#include <optional>

namespace full_auto::menu {
struct PauseRect { float left,top,right,bottom; };
struct PauseDrawKey {
  std::uint32_t receiver,root,child,leaf;
  std::uint64_t generation;
  bool operator==(const PauseDrawKey&) const = default;
};
class PauseDraw {
 public:
  static bool Valid(PauseRect r) {
    return std::isfinite(r.left) && std::isfinite(r.top) &&
           std::isfinite(r.right) && std::isfinite(r.bottom) &&
           r.left >= 0 && r.top >= 0 && r.right <= 1 && r.bottom <= 1 &&
           r.right-r.left > .008f && r.bottom-r.top > .008f;
  }
  static bool Fresh(std::uint64_t now,std::uint64_t then) {
    return then && now >= then && now-then <= 80;
  }
  void Record(PauseDrawKey k, std::uint64_t now, float opacity,
              std::optional<PauseRect> rect) {
    if (!k.receiver || !k.root || !k.child || !k.leaf || !k.generation || !now ||
        !(opacity >= .5f && opacity <= 1.f) || !rect || !Valid(*rect)) {
      Invalidate();
      return;
    }
    const auto& r=*rect;
    if (k==key_ && Fresh(now,stamp_) &&
        std::abs(r.left-rect_.left)<.002f && std::abs(r.top-rect_.top)<.002f &&
        std::abs(r.right-rect_.right)<.002f && std::abs(r.bottom-rect_.bottom)<.002f) {
      if (now-stamp_ < 8) return;
      settled_ = true;
    } else {
      settled_ = false;
    }
    key_=k;stamp_=now;rect_=r;
  }
  std::optional<PauseRect> Lookup(PauseDrawKey k,std::uint64_t now) const {
    if (!settled_ || k!=key_ || !Fresh(now,stamp_)) return {};
    return rect_;
  }
  void Invalidate() { key_={}; stamp_=0; settled_=false; }
 private:
  PauseDrawKey key_{};
  PauseRect rect_{};
  std::uint64_t stamp_{};
  bool settled_{};
};
}
