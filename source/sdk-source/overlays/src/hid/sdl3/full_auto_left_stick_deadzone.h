#pragma once
#include <cstdint>
namespace full_auto {
constexpr void ApplyLeftStickDeadzone(std::int16_t& x, std::int16_t& y, int percent) noexcept {
  if (percent <= 0 || percent > 40) return;
  const auto xx = static_cast<std::int64_t>(x);
  const auto yy = static_cast<std::int64_t>(y);
  const auto cutoff = static_cast<std::int64_t>(32767) * percent;
  if ((xx * xx + yy * yy) * 10000 <= cutoff * cutoff) x = y = 0;
}
}
