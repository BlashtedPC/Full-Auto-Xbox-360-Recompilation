// Draw every Guide and panel string through this instead of ImDrawList::AddText: it orders Arabic
// and Hebrew right to left (line by line when wrapped).
#pragma once

#include <cstring>
#include <string>

#include <imgui.h>

#include "guide_shape.h"

namespace guide_lang {

inline void AddText(ImDrawList& dl, ImFont* font, float size, ImVec2 pos, ImU32 col, const char* begin,
                    const char* end = nullptr, float wrap = 0.0f) {
  if (!end) end = begin + std::strlen(begin);
  const std::string_view text(begin, size_t(end - begin));
  if (!HasArabic(text)) {
    dl.AddText(font, size, pos, col, begin, end, wrap);
    return;
  }
  float y = pos.y;
  for (const char* at = begin; at < end; y += size) {
    const char* newline = static_cast<const char*>(std::memchr(at, '\n', size_t(end - at)));
    const char* stop = newline ? newline : end;
    if (wrap > 0.0f) {
      const char* cut = font->CalcWordWrapPosition(size, at, stop, wrap);
      if (cut > at) stop = cut;
    }
    const std::string_view line(at, size_t(stop - at));
    const std::string visual = Visual(line);
    // Wrapped blocks read from the right edge.
    const float x = wrap > 0.0f ? pos.x + wrap - font->CalcTextSizeA(size, FLT_MAX, 0.0f, visual.c_str()).x : pos.x;
    dl.AddText(font, size, ImVec2(x, y), col, visual.c_str());
    at = stop;
    while (at < end && *at == ' ') ++at;
    if (at < end && *at == '\n') ++at;
  }
}

inline void AddText(ImDrawList& dl, ImVec2 pos, ImU32 col, const char* begin, const char* end = nullptr) {
  AddText(dl, ImGui::GetFont(), ImGui::GetFontSize(), pos, col, begin, end);
}

}  // namespace guide_lang
