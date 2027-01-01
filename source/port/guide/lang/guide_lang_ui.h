// ImGui calls that show the player's language. Same arguments as the ImGui originals; in English
// they pass straight through. A translated label keeps an ID built from the English one.
#pragma once

#include <cstdarg>
#include <cstdio>
#include <string>

#include <imgui.h>
#include <imgui_internal.h>

#include "guide_lang.h"
#include "guide_text.h"

namespace gl {

inline std::string Format(const char* format, va_list args) {
  va_list measure;
  va_copy(measure, args);
  const int length = std::vsnprintf(nullptr, 0, format, measure);
  va_end(measure);
  if (length <= 0) return {};
  std::string out(size_t(length), '\0');
  std::vsnprintf(out.data(), out.size() + 1, format, args);
  return out;
}

inline std::string Label(const char* label) {
  if (guide_lang::Current() == 0) return label;
  const std::string_view all(label);
  const std::string_view shown = all.substr(0, all.find("##"));
  if (shown.empty()) return label;
  const std::string_view translated = guide_lang::Tr(shown);
  if (translated == shown) return label;
  const size_t id = all.find("###");
  return (guide_lang::HasArabic(translated) ? guide_lang::Visual(translated) : std::string(translated)) + (id == std::string_view::npos ? "###" + std::string(all) : std::string(all.substr(id)));
}

inline void TextUnformatted(const char* begin, const char* end = nullptr) {
  const std::string_view text = guide_lang::Tr(end ? std::string_view(begin, end - begin) : std::string_view(begin));
  if (!guide_lang::HasArabic(text)) {
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
    return;
  }
  // Right-to-left text is put in drawing order line by line, so ImGui's own wrapping can't be used.
  const bool wraps = ImGui::GetCurrentWindow()->DC.TextWrapPos >= 0.0f;
  const float width = wraps ? ImGui::GetContentRegionAvail().x : 0.0f;
  const ImVec2 size = ImGui::CalcTextSize(text.data(), text.data() + text.size(), false, wraps ? width : -1.0f);
  guide_lang::AddText(*ImGui::GetWindowDrawList(), ImGui::GetFont(), ImGui::GetFontSize(), ImGui::GetCursorScreenPos(),
                      ImGui::GetColorU32(ImGuiCol_Text), text.data(), text.data() + text.size(), width);
  ImGui::Dummy(size);
}

inline void Text(const char* format, ...) {
  va_list args;
  va_start(args, format);
  const std::string text = Format(format, args);
  va_end(args);
  TextUnformatted(text.c_str());
}

inline void TextDisabled(const char* format, ...) {
  va_list args;
  va_start(args, format);
  const std::string text = Format(format, args);
  va_end(args);
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
  TextUnformatted(text.c_str());
  ImGui::PopStyleColor();
}

inline void TextColored(const ImVec4& color, const char* format, ...) {
  va_list args;
  va_start(args, format);
  const std::string text = Format(format, args);
  va_end(args);
  ImGui::PushStyleColor(ImGuiCol_Text, color);
  TextUnformatted(text.c_str());
  ImGui::PopStyleColor();
}

inline void TextWrapped(const char* format, ...) {
  va_list args;
  va_start(args, format);
  const std::string text = Format(format, args);
  va_end(args);
  ImGui::PushTextWrapPos(0.0f);
  TextUnformatted(text.c_str());
  ImGui::PopTextWrapPos();
}

// A theme's button colour can be as light as its text (white key faces), which left the label invisible.
struct ReadableButton {
  int pushed = 0;
  ReadableButton() {
    const ImVec4 fill = ImGui::GetStyleColorVec4(ImGuiCol_Button);
    if (fill.x * .299f + fill.y * .587f + fill.z * .114f <= .6f) return;
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(.08f, .09f, .11f, 1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(fill.x * .85f, fill.y * .85f, fill.z * .85f, 1));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(fill.x * .7f, fill.y * .7f, fill.z * .7f, 1));
    pushed = 3;
  }
  ~ReadableButton() { ImGui::PopStyleColor(pushed); }
};
inline bool Button(const char* label, const ImVec2& size = ImVec2(0, 0)) {
  const ReadableButton readable;
  return ImGui::Button(Label(label).c_str(), size);
}

inline bool Selectable(const char* label, bool selected = false, ImGuiSelectableFlags flags = 0,
                       const ImVec2& size = ImVec2(0, 0)) {
  return ImGui::Selectable(Label(label).c_str(), selected, flags, size);
}

inline bool Checkbox(const char* label, bool* value) { return ImGui::Checkbox(Label(label).c_str(), value); }

inline bool BeginCombo(const char* label, const char* preview, ImGuiComboFlags flags = 0) {
  const std::string shown = guide_lang::Trs(preview ? preview : "");
  return ImGui::BeginCombo(Label(label).c_str(), preview ? shown.c_str() : nullptr, flags);
}

// Both use the same label, so the popup's ID matches.
inline void OpenPopup(const char* name, ImGuiPopupFlags flags = 0) { ImGui::OpenPopup(Label(name).c_str(), flags); }
inline bool BeginPopupModal(const char* name, bool* open = nullptr, ImGuiWindowFlags flags = 0) {
  return ImGui::BeginPopupModal(Label(name).c_str(), open, flags);
}

inline bool SmallButton(const char* label) {
  const ReadableButton readable;
  return ImGui::SmallButton(Label(label).c_str());
}
inline void SeparatorText(const char* label) { ImGui::SeparatorText(Label(label).c_str()); }
inline bool InputText(const char* label, char* buffer, size_t size, ImGuiInputTextFlags flags = 0) {
  return ImGui::InputText(Label(label).c_str(), buffer, size, flags);
}
inline bool InputTextWithHint(const char* label, const char* hint, char* buffer, size_t size, ImGuiInputTextFlags flags = 0) {
  return ImGui::InputTextWithHint(Label(label).c_str(), guide_lang::Trs(hint).c_str(), buffer, size, flags);
}
inline bool SliderFloat(const char* label, float* value, float low, float high, const char* format = "%.3f", ImGuiSliderFlags flags = 0) {
  return ImGui::SliderFloat(Label(label).c_str(), value, low, high, format, flags);
}

}  // namespace gl
