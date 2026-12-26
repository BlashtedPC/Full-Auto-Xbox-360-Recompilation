#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace full_auto::theme_art {
using Rgba = std::vector<uint8_t>;
struct Image { Rgba pixels; int w = 0, h = 0; };

inline std::array<float, 4> CoverUv(float iw, float ih, float w, float h) {
  if (!(iw > 0 && ih > 0 && w > 0 && h > 0)) return {0, 0, 1, 1};
  const float scale = std::max(w / iw, h / ih);
  const float u = w / (scale * iw), v = h / (scale * ih);
  return {(1-u)*0.5f, (1-v)*0.5f, (1+u)*0.5f, (1+v)*0.5f};
}

inline Image Half(const uint8_t* src, int w, int h) {
  Image out{{}, std::max(1, w / 2), std::max(1, h / 2)};
  out.pixels.resize(std::size_t(out.w) * out.h * 4);
  for (int y = 0; y < out.h; ++y) {
    for (int x = 0; x < out.w; ++x) {
      const int cy = std::min(2*y+1, h-1), cx = std::min(2*x+1, w-1);
      for (int c = 0; c < 4; ++c) {
        const auto at = [&](int sx, int sy) { return src[(std::size_t(sy)*w+sx)*4+c]; };
        out.pixels[(std::size_t(y)*out.w+x)*4+c] =
            uint8_t((at(x*2, y*2) + at(cx, y*2) + at(x*2, cy) + at(cx, cy)) / 4);
      }
    }
  }
  return out;
}

inline void BoxPass(const Rgba& src, Rgba& dst, int count, int length,
                    std::size_t stride, std::size_t step, int r) {
  const int window = 2*r+1;
  for (int line = 0; line < count; ++line) {
    const auto start = std::size_t(line)*stride;
    for (int c = 0; c < 4; ++c) {
      const auto at = [&](int i) { return int(src[start + std::size_t(std::clamp(i, 0, length-1))*step + c]); };
      int sum = 0;
      for (int i = -r; i <= r; ++i) sum += at(i);
      for (int i = 0; i < length; ++i) {
        dst[start + std::size_t(i)*step + c] = uint8_t(sum/window);
        sum += at(i+r+1) - at(i-r);
      }
    }
  }
}

// UNO's half-resolution three-box approximation, bounded to 1024 pixels per
// side for theme work. Source decode limits are checked before this function.
inline Image BlurImage(const uint8_t* src, int w, int h, float amount) {
  auto image = Half(src, w, h);
  while (std::max(image.w, image.h) > 1024)
    image = Half(image.pixels.data(), image.w, image.h);
  const int r = std::max(1, int(std::round(amount * 48.0f * float(image.h) / 540.0f / 3.0f)));
  Rgba work(image.pixels.size());
  const std::size_t line = std::size_t(image.w) * 4;
  for (int pass = 0; pass < 3; ++pass) {
    BoxPass(image.pixels, work, image.h, image.w, line, 4, r);
    BoxPass(work, image.pixels, image.w, image.h, 4, line, r);
  }
  return image;
}
}  // namespace full_auto::theme_art
