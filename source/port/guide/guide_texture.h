#pragma once

#include <memory>
#include <string_view>
#include <cstdint>
#include <vector>

struct ImTextureData;

namespace full_auto {
struct GuideTextureDeleter {
  void operator()(ImTextureData* texture) const;
};
using GuideTexture = std::unique_ptr<ImTextureData, GuideTextureDeleter>;

// Straight RGBA pixels of an embedded PNG.
bool DecodeGuidePixels(std::string_view bytes, std::vector<uint8_t>& out, int& width, int& height);
GuideTexture DecodeGuideTexture(std::string_view bytes, float blur = 0.0f);
}  // namespace full_auto
