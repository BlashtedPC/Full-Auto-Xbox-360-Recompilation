// The equipped paint job and decal, composed into the car's sheet and handed to the renderer.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <windows.h>
#include "full_auto_car_art.inc"
#include "full_auto_reward_preview_model.h"
#include "../guide_texture.h"

namespace full_auto::car_paint {

inline constexpr int kSide = 1024;

inline bool Load(std::string_view id, std::vector<uint8_t>& pixels, int& side) {
  for (const auto& art : reward_preview::kAssets) {
    if (art.id != id) continue;
    for (const auto& picture : car_art::kPictures) {
      if (picture.slot != art.slot) continue;
      int height = 0;
      return DecodeGuidePixels({reinterpret_cast<const char*>(picture.bytes),
                                static_cast<size_t>(picture.size)}, pixels, side, height) &&
             side == height;
    }
  }
  return false;
}

// Blends the sticker into a square of the sheet centred on (cx, cy), turned by quarter
// turns clockwise so it reads upright on that panel.
inline void Stick(std::vector<uint8_t>& sheet, const std::vector<uint8_t>& art, int from, int cx,
                  int cy, int size, int turns) {
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x) {
      int u = x, v = y;
      for (int t = 0; t < turns; ++t) {
        const int old = u;
        u = v;
        v = size - 1 - old;
      }
      // Average the source texels this sheet texel covers.
      unsigned sum[4]{}, count = 0;
      for (int sy = v * from / size; sy < std::max((v + 1) * from / size, v * from / size + 1); ++sy)
        for (int sx = u * from / size; sx < std::max((u + 1) * from / size, u * from / size + 1); ++sx) {
          const uint8_t* p = &art[(size_t(sy) * from + sx) * 4];
          for (int k = 0; k < 3; ++k) sum[k] += p[k] * p[3];
          sum[3] += p[3];
          ++count;
        }
      if (!sum[3]) continue;
      uint8_t* to = &sheet[(size_t(cy - size / 2 + y) * kSide + (cx - size / 2 + x)) * 4];
      const unsigned alpha = sum[3] / count;
      const unsigned under = to[3] * (255 - alpha) / 255, out = alpha + under;
      for (int k = 0; k < 3; ++k)
        to[k] = static_cast<uint8_t>((sum[k] / sum[3] * alpha + to[k] * under) / std::max(out, 1u));
      to[3] = static_cast<uint8_t>(out);
    }
}

// Either id may be empty. With no paint the sheet stays clear around the decal and the
// renderer fills it with the car's own colour.
inline void Apply(std::string_view paint, std::string_view decal) {
  using Set = void (*)(const void*, uint32_t);
  const auto renderer = GetModuleHandleW(L"rexgpu-xenos-d3d12.dll");
  const auto set = renderer ? reinterpret_cast<Set>(GetProcAddress(renderer, "FullAutoSetCarPaint")) : nullptr;
  if (!set) return;
  std::vector<uint8_t> sheet, art;
  int side = 0;
  const bool painted = !paint.empty() && Load(paint, sheet, side) && side == kSide;
  if (!painted) sheet.assign(size_t(kSide) * kSide * 4, 0);
  int from = 0;
  const bool stuck = !decal.empty() && Load(decal, art, from) && from > 0;
  if (stuck) {
    Stick(sheet, art, from, 480, 896, 124, 0);  // left doors
    Stick(sheet, art, from, 480, 384, 124, 2);  // right doors
    Stick(sheet, art, from, 640, 640, 132, 3);  // roof, read from behind
    Stick(sheet, art, from, 884, 640, 160, 3);  // trunk lid
  }
  if (painted || stuck) set(sheet.data(), kSide);
  else set(nullptr, 0);
}


}  // namespace full_auto::car_paint
