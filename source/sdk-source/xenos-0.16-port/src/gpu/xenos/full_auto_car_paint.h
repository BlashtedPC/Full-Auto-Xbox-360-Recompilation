#pragma once
// Full Auto car paint: the car bodies are plain white 64x64 sheets that the
// game multiplies by the skin colour.
#include <cstddef>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <unordered_set>
#include <vector>

namespace full_auto_paint {
inline std::mutex mutex;
inline std::unordered_set<uint32_t> sheet_pages;  // guest base pages of white sheets
// The paint job the game asked for: square RGBA, empty when the car is stock.
inline std::vector<uint8_t> pixels;
inline uint32_t size = 0;
inline uint32_t revision = 0;
// The car's body is drawn by these two pixel shaders (menus, races).
inline bool IsBodyShader(uint64_t hash) {
  return hash == 0xc5cc86fb68f2ce0eull || hash == 0x7f56d0606299bff1ull;
}

// Byte offset of an 8-byte block of the tiled 64x64 DXT1 sheet (32-block pitch).
inline size_t BlockAt(uint32_t x, uint32_t y) {
  const uint32_t lb = 3;
  const uint32_t macro = ((x >> 5) + (y >> 5)) << (lb + 7);
  const uint32_t micro = ((x & 7) + ((y & 6) << 2)) << lb;
  const uint32_t off =
      macro + ((micro & ~15u) << 1) + (micro & 15) + ((y & 8) << (3 + lb)) + ((y & 1) << 4);
  return (((off & ~511u) << 3) + ((off & 448) << 2) + (off & 63) + ((y & 16) << 7) +
          (((((y & 8) >> 2) + (x >> 3)) & 3) << 6));
}
}  // namespace full_auto_paint
