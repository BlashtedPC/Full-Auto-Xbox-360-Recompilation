// From the UNO port: HUD renderer. Only title state, fonts API and the UNO-only challenge/ticker are adapted.
constexpr ImU32 kPanelGold = IM_COL32(255, 217, 133, 255);
constexpr ImU32 kPanelCream = IM_COL32(255, 245, 223, 255);
constexpr ImU32 kPanelMuted = IM_COL32(225, 196, 156, 255);

void DrawUnoPanel(ImDrawList& draw, ImVec2 start, ImVec2 end, float radius, float opacity = 1) {
  draw.AddRectFilled(start, end, IM_COL32(36, 12, 20, int(245 * opacity)), radius);
  draw.AddRect(start, end, IM_COL32(209, 154, 79, int(132 * opacity)), radius);
}

std::string FormatClock(std::time_t now) {
  std::tm local{};
  bool use_24_hour = true;
#if defined(_WIN32)
  if (localtime_s(&local, &now) != 0) return {};
  DWORD time_mode = 0;
  use_24_hour = GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_ITIME | LOCALE_RETURN_NUMBER,
                               reinterpret_cast<wchar_t*>(&time_mode),
                               sizeof(time_mode) / sizeof(wchar_t)) && time_mode != 0;
#else
  if (!localtime_r(&now, &local)) return {};
#endif
  char buffer[16];
  const int hour = local.tm_hour;
  if (use_24_hour) {
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d", hour, local.tm_min);
  } else {
    std::snprintf(buffer, sizeof(buffer), "%d:%02d%s", (hour + 11) % 12 + 1, local.tm_min,
                  hour < 12 ? "am" : "pm");
  }
  return buffer;
}

const std::string& ClockText() {
  const auto now = std::time(nullptr);
  static std::time_t previous_minute = -1;
  static std::string clock;
  if (const auto minute = now / 60; minute != previous_minute) {
    previous_minute = minute;
    clock = FormatClock(now);
  }
  return clock;
}

#include "full_auto_ticker.inc"

void DrawClock(const ImGuiViewport& viewport, const char* fps, bool ticker_clear) {
  const std::string clock = hud_settings.show_clock.Get() ? ClockText() : std::string();
  char combined[48]{};
  const char* label = clock.c_str();
  if (fps && *fps) {
    std::snprintf(combined, sizeof(combined), "%s%s%s", clock.c_str(), clock.empty() ? "" : "  |  ", fps);
    label = combined;
  }

  const float scale = std::clamp(std::min(viewport.Size.y / 540.0f, viewport.Size.x / 960.0f), 0.4f, 4.0f);
  const float inset = 16.0f * scale;
  // The clock/FPS box and the ticker are drawn 15% smaller; their margins stay.
  const float box = 0.85f * scale;
  const float pad_x = 9.0f * box;
  const float pad_y = 4.0f * box;
  const float font_size = 13.0f * box;
  auto* font = GuideShell::SemiboldFont();
  auto* draw = ImGui::GetBackgroundDrawList();
  const ImVec2 edge{viewport.Pos.x + viewport.Size.x - inset, viewport.Pos.y + 10.0f * scale};
  const auto size = font->CalcTextSizeA(font_size, FLT_MAX, 0, label);
  const ImVec2 start{edge.x - size.x - 2 * pad_x, edge.y};
  const float height = font_size + 2 * pad_y;
  if (hud_settings.show_ticker.Get()) DrawFullAutoTicker(viewport, start, height, box, ticker_clear);
  else ResetFullAutoTickerTiming();
  if (!*label) return;
  DrawUnoPanel(*draw, start, {edge.x, edge.y + height}, 5 * box);
  guide_lang::AddText(*draw, font, font_size, {start.x + pad_x, start.y + pad_y}, kPanelGold, label);
}

struct UnoHudSidebar { ImVec2 top_left; float right; float pad; };
std::optional<UnoHudSidebar> DrawUnoHud(const ImGuiIO& io, const ImGuiViewport* viewport, const char* match_count,
                const char* message, const char* creator, const char* thanks) {
  const float viewport_scale = std::clamp(std::min(io.DisplaySize.y / 1080.0f,
                                                    io.DisplaySize.x / 1920.0f), 0.2f, 3.0f);
  const float scale = (0.72f * 1.2f * 1.2f * 1.2f) * viewport_scale;
  const float margin = 24.0f * viewport_scale;
  const float pad = 13.0f * scale;
  const float width = std::min(426.0f * scale, viewport->WorkSize.x - 2 * margin);
  if (width < 2 * pad) return {};

  auto* regular = GuideShell::RegularFont();
  auto* semibold = GuideShell::SemiboldFont();
  const float size = 18.0f * scale;
  const float wrap = width - 2 * pad;
  const auto height = [&](ImFont* font, const char* line) {
    return font->CalcTextSizeA(size, FLT_MAX, wrap, line).y;
  };
  struct MenuText {
    const char* text;
    ImFont* font;
    ImU32 color;
    bool divider = false;
  };
  const std::string matches = guide_lang::Trs(match_count);
  const std::array<MenuText, 4> lines{{
      {matches.c_str(), semibold, kPanelGold},
      {message, regular, kPanelCream},
      {creator, semibold, kPanelGold, true},
      {thanks, regular, kPanelMuted},
  }};
  const float gap = 7.0f * scale;
  // Lines the player has hidden are empty and take no space.
  float panel_height = 2 * pad - gap;
  for (const auto& line : lines)
    if (*line.text) panel_height += height(line.font, line.text) + gap;
  // The game picture stays 16:9: keep clear of its prompts when the window has black bars.
  const float picture = std::min(viewport->WorkSize.y, viewport->WorkSize.x * 9.0f / 16.0f);
  const float bar = (viewport->WorkSize.y - picture) * 0.5f;
  const ImVec2 end{viewport->WorkPos.x + viewport->WorkSize.x - margin,
                   viewport->WorkPos.y + viewport->WorkSize.y - bar - margin - picture * 0.15f};
  const ImVec2 start{end.x - width, end.y - panel_height};
  if (start.y < viewport->WorkPos.y) return {};

  if (panel_height <= 2 * pad) return UnoHudSidebar{end, end.x, pad};
  auto* draw = ImGui::GetBackgroundDrawList();
  DrawUnoPanel(*draw, start, end, 9 * scale);
  const float x = start.x + pad;
  float y = start.y + pad;
  for (size_t i = 0; i < lines.size(); ++i) {
    const auto& line = lines[i];
    if (!*line.text) continue;
    if (line.divider && y > start.y + pad) {
      draw->AddLine({x, y - gap / 2}, {end.x - pad, y - gap / 2}, IM_COL32(167, 112, 65, 130));
    }
    guide_lang::AddText(*draw, line.font, size, {x, y}, line.color, line.text, nullptr, wrap);
    y += height(line.font, line.text) + gap;
  }
  return UnoHudSidebar{start,end.x,pad};
}
