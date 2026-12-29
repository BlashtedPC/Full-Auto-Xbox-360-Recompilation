// Text shaping (HarfBuzz) for scripts whose letters join or stack. Each shaped cluster (a letter with its
// marks, or an Indic syllable) becomes one private-use character, so measuring, wrapping and clipping need
// no changes and can never split a cluster. guide_shaper.cpp draws those characters into the font atlas.
#pragma once

#include <string>
#include <string_view>

struct ImFontAtlas;

namespace guide_lang::shaper {

// Right-to-left clusters come first so guide_text.h can recognise them; left-to-right ones follow.
inline constexpr char32_t kFirstRtl = 0xE000, kFirstLtr = 0xE800, kEnd = 0xF900;

// Use this font file (and face, for a .ttc) for `code`. False when the language needs no shaping or the
// font cannot be read.
bool Load(const std::string& path, int face, std::string_view code);
bool Ready();
// The text with its runs in the loaded language's script replaced by cluster characters, in typing order.
std::string Shape(std::string_view text);
// Merge the cluster characters into the font added last, at the same size.
void Merge(ImFontAtlas* atlas, float size);

// What can draw a font file: Dear ImGui itself (stb_truetype), only HarfBuzz (CFF2 fonts, such as the
// CJK font on newer Android, which stb_truetype cannot open and Dear ImGui crashes on), or nothing.
enum class Reader { kNone, kImGui, kOutlines };
// `probe` is a character the font has to have to be of any use.
Reader Inspect(const std::string& path, int face, char32_t probe);
// Merge a kOutlines font into the font added last, at the same size.
void MergeOutlines(ImFontAtlas* atlas, float size, const std::string& path, int face);

}  // namespace guide_lang::shaper
