#pragma once

#include <memory>
#include <string_view>

struct ImTextureData;

namespace full_auto {
struct GuideTextureDeleter {
  void operator()(ImTextureData* texture) const;
};
using GuideTexture = std::unique_ptr<ImTextureData, GuideTextureDeleter>;

GuideTexture DecodeGuideTexture(std::string_view bytes, float blur = 0.0f);
}  // namespace full_auto
