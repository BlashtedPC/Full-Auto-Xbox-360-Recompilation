// Original UNO Guide drawing routines, with a small ReXGlue 0.14 host bridge.
namespace uno_frame {
namespace color {
inline constexpr ImU32 kGreen = IM_COL32(108, 176, 64, 255);
inline constexpr ImU32 kText = IM_COL32(240, 243, 247, 255);
inline constexpr ImU32 kTextDim = IM_COL32(176, 186, 199, 255);
inline constexpr ImU32 kBlade = IM_COL32(52, 61, 74, 245);
inline constexpr ImU32 kBladeStrip = IM_COL32(38, 45, 55, 255);
inline constexpr ImU32 kSideBlade = IM_COL32(233, 236, 241, 235);
inline constexpr ImU32 kSideBladeFar = IM_COL32(214, 219, 226, 215);
inline constexpr ImU32 kSideText = IM_COL32(86, 92, 102, 255);
inline constexpr ImU32 kGreenLight = IM_COL32(132, 196, 84, 255);
inline constexpr ImU32 kButtonA = IM_COL32(96, 172, 52, 255);
inline constexpr ImU32 kButtonB = IM_COL32(214, 40, 40, 255);
inline constexpr ImU32 kButtonX = IM_COL32(32, 108, 214, 255);
inline constexpr ImU32 kButtonY = IM_COL32(236, 186, 22, 255);
inline constexpr ImU32 kWhite = IM_COL32(255, 255, 255, 255);
}
constexpr float kPi = 3.14159265358979323846f;
ImFont* Regular() { return GuideShell::RegularFont(); }
ImFont* Semibold() { return GuideShell::SemiboldFont(); }
ImFont* Light() { return GuideShell::LightFont(); }
ImVec2 Measure(ImFont* f, float size, std::string_view text) {
  text = guide_lang::Tr(text);
  return f->CalcTextSizeA(size, FLT_MAX, 0, text.data(), text.data() + text.size());
}
void Text(ImDrawList* dl, ImFont* f, float size, ImVec2 p, ImU32 ink, std::string_view text) {
  text = guide_lang::Tr(text);
  guide_lang::AddText(*dl, f, size, ImVec2(std::floor(p.x), std::floor(p.y)), ink, text.data(), text.data()+text.size());
}
ImU32 WithAlpha(ImU32 col, float alpha) {
  const float a = float((col >> IM_COL32_A_SHIFT) & 0xFF) * std::clamp(alpha, 0.0f, 1.0f);
  return (col & ~IM_COL32_A_MASK) | (ImU32(a + 0.5f) << IM_COL32_A_SHIFT);
}
void TextVertical(ImDrawList* dl, ImFont* font, float size, ImVec2 center, ImU32 col,
                  std::string_view text) {
  const ImVec2 extent = Measure(font, size, text);
  const int first = dl->VtxBuffer.Size;
  Text(dl, font, size, ImVec2(center.x - extent.x * 0.5f, center.y - extent.y * 0.5f), col, text);
  // Turn 90 degrees clockwise about the centre: (x, y) -> (-y, x).
  for (int i = first; i < dl->VtxBuffer.Size; ++i) {
    ImVec2& p = dl->VtxBuffer[i].pos;
    const float dx = p.x - center.x;
    const float dy = p.y - center.y;
    p = ImVec2(center.x - dy, center.y + dx);
  }
}
void Shadow(ImDrawList* dl, ImVec2 min, ImVec2 max, float rounding, float spread, float alpha) {
  constexpr int kSteps = 8;
  for (int i = kSteps; i >= 1; --i) {
    const float t = float(i) / kSteps;
    const float grow = spread * t;
    const float a = alpha * (1.0f - t) * (1.0f - t) * 0.35f;
    dl->AddRectFilled(ImVec2(min.x - grow, min.y - grow * 0.6f), ImVec2(max.x + grow, max.y + grow),
                      IM_COL32(0, 0, 0, int(a * 255)), rounding + grow);
  }
}

void FaceButton(ImDrawList* dl, ImVec2 center, float radius, char letter) {
  ImU32 col = color::kButtonA;
  switch (letter) {
    case 'B': col = color::kButtonB; break;
    case 'X': col = color::kButtonX; break;
    case 'Y': col = color::kButtonY; break;
    default: break;
  }
  dl->AddCircleFilled(center, radius, col, 32);
  // A soft highlight across the top, as on the 360 buttons.
  dl->AddCircleFilled(ImVec2(center.x, center.y - radius * 0.28f), radius * 0.62f,
                      IM_COL32(255, 255, 255, 34), 32);
  dl->AddCircle(center, radius, IM_COL32(0, 0, 0, 70), 32, std::max(1.0f, radius * 0.08f));
  const char text[2] = {letter, 0};
  const float size = radius * 1.35f;
  const ImVec2 extent = Measure(Semibold(), size, text);
  Text(dl, Semibold(), size, ImVec2(center.x - extent.x * 0.5f, center.y - extent.y * 0.52f),
       color::kWhite, text);
}

std::string Upper(std::string_view text) {
  std::string result(text);
  for (char& c : result) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  // Accented Latin-1 lowercase letters (UTF-8 C3 A0..BE, except the division sign).
  for (size_t i = 0; i + 1 < result.size(); ++i) {
    const auto next = static_cast<unsigned char>(result[i + 1]);
    if (static_cast<unsigned char>(result[i]) == 0xC3 && next >= 0xA0 && next <= 0xBE && next != 0xB7) result[i + 1] = static_cast<char>(next - 0x20);
  }
  return result;
}

float CapsWidth(ImFont* font, float size, std::string_view text, float spacing) {
  const std::string upper = guide_lang::TrCapitals(text);
  const size_t letters = static_cast<size_t>(std::ranges::count_if(upper, [](char c) { return (c & 0xC0) != 0x80; }));
  return Measure(font, size, upper).x + spacing * float(std::max<size_t>(letters, 1) - 1);
}

void Caps(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 col, std::string_view text,
          float spacing) {
  const std::string upper = guide_lang::TrCapitals(text);
  // Joined and right-to-left scripts can't be drawn letter by letter.
  if (guide_lang::WholeWords(upper)) {
    guide_lang::AddText(*dl, font, size, pos, col, upper.c_str());
    return;
  }
  float x = pos.x;
  size_t i = 0;
  while (i < upper.size()) {
    // Step one UTF-8 character at a time.
    size_t len = 1;
    const unsigned char c = static_cast<unsigned char>(upper[i]);
    if (c >= 0xF0) len = 4;
    else if (c >= 0xE0) len = 3;
    else if (c >= 0xC0) len = 2;
    const std::string_view ch(upper.data() + i, std::min(len, upper.size() - i));
    Text(dl, font, size, ImVec2(x, pos.y), col, ch);
    x += Measure(font, size, ch).x + spacing;
    i += len;
  }
}

struct LegendHint { char button; const char* key; const char* label; };

enum class ReferenceGlyphKind { kBell,kPeople,kAddPerson,kTrophy,kCrate,kInvite,kInfo,kCheck };
inline void ReferenceGlyph(ImDrawList* dl, ReferenceGlyphKind glyph, ImVec2 c, float s, ImU32 col) {
  const float t = std::max(1.5f, s * 0.08f);  // stroke
  switch (glyph) {
    case ReferenceGlyphKind::kBell: {
      const float w = s * 0.62f;
      dl->PathArcTo(ImVec2(c.x, c.y - s * 0.08f), w * 0.5f, kPi, 2 * kPi, 16);
      dl->PathLineTo(ImVec2(c.x + w * 0.5f, c.y + s * 0.22f));
      dl->PathLineTo(ImVec2(c.x + w * 0.62f, c.y + s * 0.3f));
      dl->PathLineTo(ImVec2(c.x - w * 0.62f, c.y + s * 0.3f));
      dl->PathLineTo(ImVec2(c.x - w * 0.5f, c.y + s * 0.22f));
      dl->PathStroke(col, ImDrawFlags_Closed, t);
      dl->AddCircleFilled(ImVec2(c.x, c.y + s * 0.4f), s * 0.07f, col);
      dl->AddCircleFilled(ImVec2(c.x, c.y - s * 0.42f), s * 0.05f, col);
      break;
    }
    case ReferenceGlyphKind::kPeople: {
      for (float dx : {-0.18f, 0.2f}) {
        const ImVec2 head(c.x + dx * s, c.y - s * 0.16f);
        dl->AddCircleFilled(head, s * 0.15f, col, 20);
        dl->PathArcTo(ImVec2(head.x, c.y + s * 0.38f), s * 0.24f, kPi, 2 * kPi, 16);
        dl->PathFillConvex(col);
      }
      break;
    }
    case ReferenceGlyphKind::kAddPerson: {
      const ImVec2 head(c.x - s * 0.1f, c.y - s * 0.16f);
      dl->AddCircleFilled(head, s * 0.16f, col, 20);
      dl->PathArcTo(ImVec2(head.x, c.y + s * 0.4f), s * 0.27f, kPi, 2 * kPi, 16);
      dl->PathFillConvex(col);
      const ImVec2 p(c.x + s * 0.3f, c.y - s * 0.05f);
      dl->AddLine(ImVec2(p.x - s * 0.13f, p.y), ImVec2(p.x + s * 0.13f, p.y), col, t * 1.3f);
      dl->AddLine(ImVec2(p.x, p.y - s * 0.13f), ImVec2(p.x, p.y + s * 0.13f), col, t * 1.3f);
      break;
    }
    case ReferenceGlyphKind::kTrophy: {
      const float w = s * 0.46f;
      dl->PathLineTo(ImVec2(c.x - w * 0.5f, c.y - s * 0.36f));
      dl->PathLineTo(ImVec2(c.x + w * 0.5f, c.y - s * 0.36f));
      dl->PathArcTo(ImVec2(c.x, c.y - s * 0.12f), w * 0.5f, 0.0f, kPi, 16);
      dl->PathFillConvex(col);
      dl->AddCircle(ImVec2(c.x - w * 0.55f, c.y - s * 0.2f), s * 0.11f, col, 16, t);
      dl->AddCircle(ImVec2(c.x + w * 0.55f, c.y - s * 0.2f), s * 0.11f, col, 16, t);
      dl->AddRectFilled(ImVec2(c.x - s * 0.05f, c.y + s * 0.1f), ImVec2(c.x + s * 0.05f, c.y + s * 0.28f),
                        col);
      dl->AddRectFilled(ImVec2(c.x - s * 0.2f, c.y + s * 0.28f), ImVec2(c.x + s * 0.2f, c.y + s * 0.38f),
                        col, s * 0.03f);
      break;
    }
    case ReferenceGlyphKind::kCrate: {
      const ImVec2 a(c.x - s * 0.36f, c.y - s * 0.32f), b(c.x + s * 0.36f, c.y + s * 0.36f);
      dl->AddRect(a, b, col, s * 0.04f, 0, t);
      dl->AddLine(ImVec2(a.x, a.y + s * 0.2f), ImVec2(b.x, a.y + s * 0.2f), col, t);
      dl->AddLine(ImVec2(a.x, b.y - s * 0.2f), ImVec2(b.x, b.y - s * 0.2f), col, t);
      dl->AddLine(ImVec2(a.x, a.y + s * 0.2f), ImVec2(b.x, b.y - s * 0.2f), col, t);
      break;
    }
    case ReferenceGlyphKind::kInvite: {
      const ImVec2 a(c.x - s * 0.4f, c.y - s * 0.26f), b(c.x + s * 0.4f, c.y + s * 0.3f);
      dl->AddRect(a, b, col, s * 0.04f, 0, t);
      dl->AddLine(a, ImVec2(c.x, c.y + s * 0.04f), col, t);
      dl->AddLine(ImVec2(b.x, a.y), ImVec2(c.x, c.y + s * 0.04f), col, t);
      break;
    }
    case ReferenceGlyphKind::kInfo: {
      dl->AddCircle(c, s * 0.4f, col, 32, t);
      dl->AddCircleFilled(ImVec2(c.x, c.y - s * 0.18f), s * 0.05f, col);
      dl->AddLine(ImVec2(c.x, c.y - s * 0.04f), ImVec2(c.x, c.y + s * 0.22f), col, t * 1.2f);
      break;
    }
    case ReferenceGlyphKind::kCheck: {
      dl->AddPolyline(std::array<ImVec2, 3>{ImVec2(c.x - s * 0.3f, c.y), ImVec2(c.x - s * 0.08f, c.y + s * 0.22f),
                                            ImVec2(c.x + s * 0.32f, c.y - s * 0.24f)}
                          .data(),
                      3, col, 0, t * 1.4f);
      break;
    }
  }
}

struct GuideDialog {
  ImVec2 display_{}, origin{}, p0{}, p1{}, list_start{}, list_end{};
  float scale = 1.0f;
  static constexpr float kMainBladeWidth = 820.0f;
  static constexpr float kSideBladeWidth = 52.0f;
  static constexpr float kBladeViewportEdgePad = 12.0f;
  static constexpr float GuideLogicalViewportWidth(unsigned count) {
    return kMainBladeWidth +
           2.0f * (kBladeViewportEdgePad + kSideBladeWidth * float(count > 0 ? count - 1 : 0));
  }
  uno_themes::Palette chrome = uno_themes::Default().light;
  ImU32 ThemeColor(uno_themes::Element part) const { return chrome.colors[part]; }
  int blade_ = 2;
  bool blurred_ = false, signed_in = false, pad = false, subpage = false;
  bool is_wii_remote = false;
  bool home_sign_out = false, theme_sort = false, theme_like = false;
  std::pair<ImVec2, ImVec2> legend_sort_hit{}, legend_like_hit{};
  std::pair<ImVec2, ImVec2> legend_back_hit{};
  bool signin_surface = false, signin_root = true;
  uno_keyboard::PadStyle pad_style;
  std::array<std::string, 5> blades_;
  std::vector<std::pair<int, std::pair<ImVec2, ImVec2>>> blade_hits_;
  float Px(float v) const { return v * scale; }
  float BladeSeeThrough() const { return 1.0f; }
  float StripSeeThrough() const { return 1.0f; }
  std::string BladeLabel(int blade) const { return blades_[blade]; }
  bool GlassPanel(ImDrawList*, ImVec2, ImVec2, float, ImU32, float, float,
                  ImDrawFlags = 0, bool = true, bool = true) { return false; }
  ImTextureData* reference_apps_icon = nullptr;
  ImTextureData* reference_system_icon = nullptr;
  ImTextureData* theme_background_texture = nullptr;
  float theme_background_alpha = 0.0f;
  void DrawThemeBackground(ImDrawList* dl, ImVec2 lo, ImVec2 hi, float rounding, float a) {
    if (!theme_background_texture || theme_background_alpha <= 0.0f) return;
    auto& t = *theme_background_texture;
    const auto uv = full_auto::theme_art::CoverUv(float(t.Width), float(t.Height), hi.x-lo.x, hi.y-lo.y);
    dl->AddImageRounded(t.GetTexRef(), lo, hi, {uv[0],uv[1]}, {uv[2],uv[3]},
                        WithAlpha(IM_COL32_WHITE, theme_background_alpha * a), rounding);
  }
  void DrawDisclaimer(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float a) {
  // Under the legend, centred on the blade.
  static constexpr const char* kText = "RexLiveless is not affiliated with Microsoft or its affiliates, All assets/layouts/sounds are recreations and not rips of original content.";
  const ImVec2 s = Measure(Regular(), Px(15), kText);
  Text(dl, Regular(), Px(15), ImVec2(std::floor((p0.x + p1.x - s.x) * 0.5f), p1.y + Px(62)), WithAlpha(ThemeColor(uno_themes::kTextDim), a),
       kText);
}
  void DrawList(ImDrawList*, ImVec2 a, ImVec2 b, float) { list_start = a; list_end = b; }
  void DrawHeader(ImDrawList*, ImVec2 a, ImVec2 b, float) { p0 = a; p1 = b; }
  float DrawHints(ImDrawList* dl, ImVec2 pos, const std::vector<LegendHint>& hints, float a) {
  float x = pos.x;
  const float y = pos.y;
  for (const LegendHint& h : hints) {
    if (pad) {
      const ImVec2 centre(x + Px(12), y);
      if (is_wii_remote) {
        const char label[]{h.button=='X'?'1':h.button=='Y'?'2':h.button,0};
        const auto font=Semibold();
        const auto size=Measure(font,Px(15),label);
        const auto color=WithAlpha(ThemeColor(uno_themes::kText),a);
        dl->AddCircle(centre,Px(11),color,24,Px(1.1f));
        Text(dl,font,Px(15),ImVec2(centre.x-size.x/2.f,y-size.y/2.f),color,label);
      } else if (pad_style.family == uno_keyboard::PadFamily::kPlayStation) {
        const float q = Px(5);
        const ImU32 ink = WithAlpha(h.button == 'A' ? IM_COL32(151, 188, 247, 255)
                                                       : IM_COL32(251, 153, 157, 255), a);
        dl->AddCircle(centre, Px(11), WithAlpha(ThemeColor(uno_themes::kTextDim), a), 24, Px(1.3f));
        if (h.button == 'X') {
          dl->AddRect(ImVec2(centre.x - q, y - q), ImVec2(centre.x + q, y + q),
                      WithAlpha(IM_COL32(231, 182, 227, 255), a), 0, 0, Px(1.7f));
        } else if (h.button == 'A') {
          dl->AddLine(ImVec2(centre.x - q, y - q), ImVec2(centre.x + q, y + q), ink, Px(1.7f));
          dl->AddLine(ImVec2(centre.x - q, y + q), ImVec2(centre.x + q, y - q), ink, Px(1.7f));
        } else {
          dl->AddCircle(centre, q, ink, 16, Px(1.7f));
        }
      } else if (pad_style.family == uno_keyboard::PadFamily::kSwitch) {
        constexpr char glyphs[] = {'?', 'A', 'B', 'X', 'Y'};
        const int physical = pad_style.face_labels[h.button == 'A' ? 0 : h.button == 'B' ? 1 : 2];
        const char label[] = {physical >= 1 && physical <= 4 ? glyphs[physical] :
                              (h.button == 'A' ? 'B' : h.button == 'B' ? 'A' : 'Y'), '\0'};
        const ImU32 ink = WithAlpha(ThemeColor(uno_themes::kText), a);
        const ImVec2 extent = Measure(Semibold(), Px(16), label);
        dl->AddCircle(centre, Px(11), ink, 24, Px(1.3f));
        Text(dl, Semibold(), Px(16), ImVec2(centre.x - extent.x * 0.5f, y - extent.y * 0.52f), ink, label);
      } else if (pad_style.family == uno_keyboard::PadFamily::kSteamController) {
        const ImU32 ink = WithAlpha(ThemeColor(uno_themes::kText), a);
        const char label[] = {h.button, '\0'};
        const ImVec2 extent = Measure(Semibold(), Px(15), label);
        dl->AddCircle(centre, Px(10), ink, 24, Px(1.35f));
        Text(dl, Semibold(), Px(15), ImVec2(centre.x - extent.x * 0.5f, y - extent.y * 0.52f), ink, label);
      } else {
        FaceButton(dl, centre, Px(12), h.button);
      }
      x += Px(30);
    } else {
      const ImVec2 ks = Measure(Semibold(), Px(14), h.key);
      dl->AddRect(ImVec2(x, y - Px(12)), ImVec2(x + ks.x + Px(14), y + Px(12)), WithAlpha(ThemeColor(uno_themes::kText), a), Px(4), 0, Px(1.5f));
      Text(dl, Semibold(), Px(14), ImVec2(x + Px(7), y - ks.y * 0.5f), WithAlpha(ThemeColor(uno_themes::kText), a), h.key);
      x += ks.x + Px(22);
    }
    Caps(dl, Semibold(), Px(14), ImVec2(x, y - Px(8)), WithAlpha(ThemeColor(uno_themes::kText), a), h.label, Px(1.2f));
    x += CapsWidth(Semibold(), Px(14), h.label, Px(1.2f)) + Px(30);
  }
  return x;
}
  void DrawLegend(ImDrawList* dl, ImVec2 pos, float a) {
  const float back_x = DrawHints(dl, pos, {{'A', "Space", "Select"}}, a);
  const float back_end = DrawHints(dl, ImVec2(back_x, pos.y),
                                   {{'B', "Esc", subpage ? "Back" : "Close"}}, a);
  legend_back_hit = {{back_x, pos.y - Px(15)}, {back_end - Px(15), pos.y + Px(15)}};
  const float x = home_sign_out
      ? DrawHints(dl, ImVec2(back_end, pos.y), {{'X', "X", "Sign Out"}}, a)
      : back_end;
  if (!signin_surface) {
    float switch_x = x;
    if (theme_sort) {
      const float end = DrawHints(dl, ImVec2(switch_x, pos.y), {{'X', "X", "Sort"}}, a);
      legend_sort_hit = {{switch_x, pos.y-Px(15)}, {end-Px(15), pos.y+Px(15)}};
      switch_x = end;
    }
    if (theme_like) {
      const float end = DrawHints(dl, ImVec2(switch_x, pos.y), {{'Y', "Y", "Like"}}, a);
      legend_like_hit = {{switch_x, pos.y-Px(15)}, {end-Px(15), pos.y+Px(15)}};
      switch_x = end;
    }
    const char* switch_label = !pad ? "Q / E  Switch"
        : is_wii_remote ? "Minus / Plus  Switch"
        : pad_style.family == uno_keyboard::PadFamily::kPlayStation ? "L1 / R1  Switch"
        : pad_style.family == uno_keyboard::PadFamily::kSwitch ? "L / R  Switch"
        : "LB / RB  Switch";
    Caps(dl, Semibold(), Px(14), ImVec2(switch_x, pos.y - Px(8)), WithAlpha(ThemeColor(uno_themes::kTextDim), a), switch_label, Px(1.2f));
  }
}
  void DrawSignIn(ImDrawList* dl, float a) {
  const float w = Px(720), h = Px(470);
  const ImVec2 c(origin.x + display_.x * 0.5f, origin.y + display_.y * 0.5f + (1.0f - a) * Px(16));
  const ImVec2 p0(std::floor(c.x - w * 0.5f), std::floor(c.y - h * 0.5f)), p1(p0.x + w, p0.y + h);
  if (!GlassPanel(dl, p0, p1, Px(12), ThemeColor(uno_themes::kBlade), 0.5f, a)) {
    Shadow(dl, p0, p1, Px(12), Px(28), a);
    dl->AddRectFilled(p0, p1, WithAlpha(ThemeColor(uno_themes::kBlade), a * BladeSeeThrough()), Px(12));
  }
  DrawThemeBackground(dl, p0, p1, Px(12), a);
  const ImVec2 s0(p0.x + Px(9), p0.y + Px(9)), s1(p0.x + Px(81), p1.y - Px(9));
  if (!GlassPanel(dl, s0, s1, Px(8), ThemeColor(uno_themes::kBladeStrip), 0.45f, a, 0, false, false)) dl->AddRectFilled(s0, s1, WithAlpha(ThemeColor(uno_themes::kBladeStrip), a * StripSeeThrough()), Px(8));
  const ImVec2 icon_c((s0.x + s1.x) * 0.5f, s0.y + Px(38));
  // The player signing in, lit on the ring.
  DrawRing(dl, icon_c, a, 0, Px(17), Px(3.5f));
  TextVertical(dl, Regular(), Px(30), ImVec2(icon_c.x, (icon_c.y + Px(40) + s1.y) * 0.5f), WithAlpha(ThemeColor(uno_themes::kText), a),
               "Sign In");
  const ImVec2 l0(s1.x + Px(12), p0.y + Px(14)), l1(p1.x - Px(14), p1.y - Px(14));
  // Title over the list on the root page.
  if (signin_root) {
    Text(dl, Light(), Px(34), ImVec2(l0.x + Px(14), l0.y), WithAlpha(ThemeColor(uno_themes::kText), a), "RexLiveless");
    Text(dl, Regular(), Px(19), ImVec2(l0.x + Px(16), l0.y + Px(44)), WithAlpha(ThemeColor(uno_themes::kTextDim), a),
           "Sign in to RexLiveless or play offline.");
    DrawList(dl, ImVec2(l0.x, l0.y + Px(84)), l1, a);
  } else {
    DrawList(dl, l0, l1, a);
  }
  DrawHeader(dl, p0, p1, a);
  DrawLegend(dl, ImVec2(p0.x + Px(20), p1.y + Px(34)), a);
  DrawDisclaimer(dl, p0, p1, a);
}
  void DrawBladeIcon(ImDrawList* dl, int blade, ImVec2 c, float a) {
    if (blade == 2) return DrawRing(dl,c,a,signed_in?0:-1,Px(17),Px(3.5f));
    const auto ink = WithAlpha(ThemeColor(uno_themes::kText),a);
    if (blade==0) return ReferenceGlyph(dl,ReferenceGlyphKind::kPeople,c,Px(40),ink);
    if (blade==1 && reference_apps_icon) {
      const float w=Px(40),h=w*24.0f/35.0f;
      dl->AddImage(reference_apps_icon->GetTexRef(),{c.x-w*.5f,c.y-h*.5f},
        {c.x+w*.5f,c.y+h*.5f},{46.f/128,47.f/128},{81.f/128,71.f/128},ink);
    } else if(blade==3 && reference_system_icon) {
      dl->AddImage(reference_system_icon->GetTexRef(),{c.x-Px(18),c.y-Px(18)},
        {c.x+Px(18),c.y+Px(18)},{0,0},{1,1},ink);
    } else if(blade==4) {
      const auto size=Measure(Semibold(),Px(30),"C");
      Text(dl,Semibold(),Px(30),{c.x-size.x*.5f,c.y-size.y*.5f},ink,"C");
    } else {
      dl->AddCircle(c,Px(12),ink,8,Px(4));
    }
  }
  void DrawMenuRow(ImDrawList* dl, ImVec2 r0, ImVec2 r1, bool selected, const char* label) {
    const float a = 1.0f;
  const bool locked_reward = false;
  if (selected) {
    const auto highlight = locked_reward ? IM_COL32(64, 70, 77, 255) : ThemeColor(uno_themes::kAccent);
    dl->AddRectFilled(r0, r1, WithAlpha(highlight, a), Px(6));
    dl->AddRectFilledMultiColor(r0, ImVec2(r1.x, (r0.y + r1.y) * 0.5f), WithAlpha(IM_COL32(255, 255, 255, 26), a),
                                WithAlpha(IM_COL32(255, 255, 255, 26), a), 0, 0);
  }
    Text(dl, Regular(), Px(26), ImVec2(r0.x + Px(18), (r0.y+r1.y-Px(26))*0.5f),
         ThemeColor(uno_themes::kText), label);
  }
  void DrawGuide(ImDrawList*,float);
  void BladeShadow(ImDrawList*,ImVec2,ImVec2,float,float,float);
  void DrawRing(ImDrawList*,ImVec2,float,int,float,float);
};
void GuideDialog::BladeShadow(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float round, float spread, float a) {
  if (!blurred_) return Shadow(dl, p0, p1, round, spread, a);
  constexpr int kRings = 12;
  const float step = spread / kRings;
  for (int i = 0; i < kRings; ++i) {
    const float d = (float(i) + 0.5f) * step;
    const float t = d / spread;
    const float alpha = a * (1.0f - t) * (1.0f - t) * 0.45f;
    dl->AddRect(ImVec2(p0.x - d, p0.y - d * 0.6f), ImVec2(p1.x + d, p1.y + d), IM_COL32(0, 0, 0, int(alpha * 255)),
                round + d, 0, step + 0.5f);
  }
}

void GuideDialog::DrawGuide(ImDrawList* dl, float a) {
  const float w = Px(kMainBladeWidth), h = Px(470), strip = Px(kSideBladeWidth);
  const ImVec2 c(origin.x + display_.x * 0.5f, origin.y + display_.y * 0.5f + Px(12) + (1.0f - a) * Px(16));
  const ImVec2 p0(std::floor(c.x - w * 0.5f), std::floor(c.y - h * 0.5f));
  const ImVec2 p1(p0.x + w, p0.y + h);
  const float round = Px(12);
  blade_hits_.clear();

  auto side = [&](int b, int level, bool left) {
    const float inset = Px(9) * float(level);
    const float x_out = left ? p0.x - strip * float(level) : p1.x + strip * float(level);
    // They tuck under the open blade, unless it's see-through: then they
    // stop at its edge, rounded only on the outside.
    const bool see_through = blurred_;
    const float tuck = see_through ? 0.0f : round * 2;
    const ImVec2 b0(left ? x_out : p1.x - tuck, p0.y + inset);
    const ImVec2 b1(left ? p0.x + tuck : x_out, p1.y - inset);
    const ImDrawFlags corners = !see_through ? ImDrawFlags_None
                                : left       ? ImDrawFlags_RoundCornersLeft
                                             : ImDrawFlags_RoundCornersRight;
    // As glass they're frosted panes of their own colour, rounded only on the outside.
    const ImU32 fill = level == 1 ? ThemeColor(uno_themes::kSideBlade) : ThemeColor(uno_themes::kSideBladeFar);
    const ImDrawFlags outside = left ? ImDrawFlags_RoundCornersLeft : ImDrawFlags_RoundCornersRight;
    if (!GlassPanel(dl, b0, b1, Px(10), fill, 0.62f, a, see_through ? outside : ImDrawFlags_RoundCornersAll)) dl->AddRectFilled(b0, b1, WithAlpha(fill, a), Px(10), corners);
    const float lx = left ? x_out + strip * 0.5f : x_out - strip * 0.5f;
    const std::string label = BladeLabel(b);
    TextVertical(dl, Regular(), Px(26), ImVec2(lx, (b0.y + b1.y) * 0.5f), WithAlpha(ThemeColor(uno_themes::kSideText), a), label);
    blade_hits_.push_back({b, {ImVec2(left ? x_out : x_out - strip, b0.y), ImVec2(left ? x_out + strip : x_out, b1.y)}});
  };
  for (int b = 0; b < blade_; ++b) side(b, blade_ - b, true);
  for (int b = int(blades_.size()) - 1; b > blade_; --b) side(b, b - blade_, false);

  // Open blade.
  if (!GlassPanel(dl, p0, p1, round, ThemeColor(uno_themes::kBlade), 0.5f, a)) {
    BladeShadow(dl, p0, p1, round, Px(28), a);
    dl->AddRectFilled(p0, p1, WithAlpha(ThemeColor(uno_themes::kBlade), a * BladeSeeThrough()), round);
  }
  DrawThemeBackground(dl, p0, p1, round, a);
  const ImVec2 s0(p0.x + Px(9), p0.y + Px(9)), s1(p0.x + Px(9) + Px(72), p1.y - Px(9));
  // The strip sits on the blade's glass, so it shows the blade rather than the game.
  if (!GlassPanel(dl, s0, s1, Px(8), ThemeColor(uno_themes::kBladeStrip), 0.45f, a, 0, false, false)) dl->AddRectFilled(s0, s1, WithAlpha(ThemeColor(uno_themes::kBladeStrip), a * StripSeeThrough()), Px(8));
  const ImVec2 icon_c((s0.x + s1.x) * 0.5f, s0.y + Px(38));
  DrawBladeIcon(dl, blade_, icon_c, a);
  const std::string label = BladeLabel(blade_);
  TextVertical(dl, Regular(), Px(30), ImVec2(icon_c.x, (icon_c.y + Px(40) + s1.y) * 0.5f),
               WithAlpha(ThemeColor(uno_themes::kText), a), label);

  const ImVec2 l0(s1.x + Px(12), p0.y + Px(14)), l1(p1.x - Px(14), p1.y - Px(14));
  DrawList(dl, l0, l1, a);

  DrawHeader(dl, p0, p1, a);
  DrawLegend(dl, ImVec2(p0.x + Px(20), p1.y + Px(34)), a);
  DrawDisclaimer(dl, p0, p1, a);
}
void GuideDialog::DrawRing(ImDrawList* dl, ImVec2 c, float a, int lit_player, float radius, float width) {
  constexpr int kQuarterOfPlayer[4] = {0, 1, 3, 2};
  const int lit_quarter = lit_player >= 0 && lit_player < 4 ? kQuarterOfPlayer[lit_player] : -1;
  const float gap = 0.2f + width / radius;  // radians between quarters' centrelines
  for (int q = 0; q < 4; ++q) {
    const float start = -kPi + q * kPi * 0.5f + gap * 0.5f;
    const float end = start + kPi * 0.5f - gap;
    const ImU32 seg = WithAlpha(q == lit_quarter ? ThemeColor(uno_themes::kAccentLight) : ThemeColor(uno_themes::kText), a);
    dl->PathArcTo(c, radius, start, end, 24);
    dl->PathStroke(seg, 0, width);
    for (float t : {start, end}) {
      dl->AddCircleFilled(ImVec2(c.x + std::cos(t) * radius, c.y + std::sin(t) * radius), width * 0.5f, seg, 12);
    }
  }
}
}  // namespace uno_frame
