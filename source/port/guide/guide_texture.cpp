#include "guide_texture.h"
#include "theme_art.h"

#include <cstring>

#include <imgui.h>
#include <imgui_internal.h>

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_NO_FAILURE_STRINGS
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_MAX_DIMENSIONS 4096
#include <stb/stb_image.h>

namespace full_auto {
void GuideTextureDeleter::operator()(ImTextureData* texture) const {
  if (ImGui::GetCurrentContext()) {
    ImGui::UnregisterUserTexture(texture);
  }
  delete texture;
}

bool DecodeGuidePixels(std::string_view bytes, std::vector<uint8_t>& out, int& width, int& height) {
  int components = 0;
  std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
      stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(bytes.data()),
                            static_cast<int>(bytes.size()), &width, &height, &components, 4),
      stbi_image_free);
  if (!pixels) return false;
  out.assign(pixels.get(), pixels.get() + static_cast<size_t>(width) * height * 4);
  return true;
}

GuideTexture DecodeGuideTexture(std::string_view bytes, float blur) {
  if (bytes.empty() || bytes.size() > 8 * 1024 * 1024) {
    return {};
  }
  const auto* data = reinterpret_cast<const stbi_uc*>(bytes.data());
  int width = 0, height = 0, components = 0;
  std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
      stbi_load_from_memory(data, static_cast<int>(bytes.size()), &width, &height, &components, 4),
      stbi_image_free);
  if (!pixels) {
    return {};
  }
  const uint8_t* source = pixels.get();
  theme_art::Image filtered;
  if (std::isfinite(blur) && blur > 0.0f) {
    filtered = theme_art::BlurImage(source, width, height, std::clamp(blur, 0.0f, 1.0f));
    source = filtered.pixels.data();
    width = filtered.w;
    height = filtered.h;
  }
  GuideTexture texture(new ImTextureData());
  texture->Create(ImTextureFormat_RGBA32, width, height);
  std::memcpy(texture->GetPixels(), source, static_cast<size_t>(width) * height * 4);
  texture->UseColors = true;
  ImGui::RegisterUserTexture(texture.get());
  return texture;
}
}  // namespace full_auto
