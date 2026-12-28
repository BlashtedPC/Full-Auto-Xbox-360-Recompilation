#pragma once
#include <cmath>
#include <cstdint>
#include <limits>

namespace recomp::steam_pad {
enum class Surface : std::uint8_t { none, native_menu, guide };
struct PointerSurface {
  Surface lane{};
  std::uint64_t title{},scene{},page{},modal{},viewport{};
  float x{},y{},width{},height{},sx{},sy{};
  friend constexpr bool operator==(PointerSurface,PointerSurface)=default;
  bool Valid() const noexcept {
    return lane!=Surface::none && title && scene && viewport &&
           std::isfinite(x)&&std::isfinite(y)&&std::isfinite(width)&&std::isfinite(height)&&
           std::isfinite(sx)&&std::isfinite(sy)&&width>2&&height>2&&sx>0&&sy>0;
  }
};
class PointerScope {
 public:
  std::uint64_t View(const PointerSurface& s) noexcept {
    if (epoch_==std::numeric_limits<std::uint64_t>::max()) return 0;
    if (!s.Valid()) { last_={}; return 0; }
    if (s!=last_) {
      if (++epoch_==std::numeric_limits<std::uint64_t>::max()) return 0;
      last_=s;
    }
    return epoch_;
  }
 private:
  PointerSurface last_{};
  std::uint64_t epoch_{};
};
}

