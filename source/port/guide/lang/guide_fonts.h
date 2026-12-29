// Which system font supplies each language's missing letters, and the names shown in the Language
// setting. Needs Dear ImGui. Another recomp calls LoadLanguageFont() before building its atlas and,
// after adding each of its own fonts, MergeLanguageFont().
#pragma once

#include <filesystem>
#include <initializer_list>
#include <string>
#include <vector>

#include <imgui.h>

#include "guide_lang.h"

namespace guide_lang {

// Latin with accents, punctuation and the Euro sign: the ranges for the Guide's own fonts.
inline const ImWchar kBaseRanges[] = {0x0020, 0x0263, 0x2013, 0x2026, 0x20AC, 0x20AC, 0};

inline const char* LanguageName(std::string_view code) {
  static constexpr struct { const char* code; const char* name; } kNames[] = {
      {"en", "English"}, {"ja", "Japanese"}, {"de", "Deutsch"}, {"fr", "Fran\xc3\xa7" "ais"}, {"es", "Espa\xc3\xb1ol"},
      {"it", "Italiano"}, {"ko", "Korean"}, {"pt", "Portugu\xc3\xaas"}, {"zh", "Chinese"}, {"tr", "Turkish"},
      {"vi", "Vietnamese"}, {"ru", "Russian"}, {"ar", "Arabic"}, {"th", "Thai"}, {"pl", "Polish"},
      {"zht", "Traditional Chinese"}, {"id", "Indonesian"}, {"nl", "Dutch"}, {"hi", "Hindi"}, {"sv", "Swedish"},
      {"cs", "Czech"}, {"uk", "Ukrainian"}, {"da", "Danish"}, {"nb", "Norwegian"}, {"fi", "Finnish"},
      {"hu", "Hungarian"}, {"ro", "Romanian"}, {"el", "Greek"}, {"he", "Hebrew"}, {"fa", "Persian"},
      {"bn", "Bengali"}, {"ms", "Malay"}, {"fil", "Filipino"}, {"sk", "Slovak"}, {"bg", "Bulgarian"},
      {"hr", "Croatian"}, {"sr", "Serbian"}, {"ur", "Urdu"}, {"ta", "Tamil"},
      {"lt", "Lithuanian"}, {"lv", "Latvian"}, {"et", "Estonian"}, {"sl", "Slovenian"}, {"ca", "Catalan"},
      {"is", "Icelandic"}, {"mr", "Marathi"}, {"af", "Afrikaans"},
      {"te", "Telugu"}, {"pa", "Punjabi"}, {"gu", "Gujarati"}, {"kn", "Kannada"}, {"ml", "Malayalam"}, {"sw", "Swahili"},
      {"am", "Amharic"}, {"ha", "Hausa"}, {"my", "Burmese"}, {"km", "Khmer"}, {"jv", "Javanese"}, {"ps", "Pashto"},
      {"uz", "Uzbek"}};
  for (const auto& entry : kNames)
    if (code == entry.code) return entry.name;
  return "English";
}

namespace fonts {

inline bool Any(std::initializer_list<std::string_view> codes) {
  for (const std::string_view code : codes)
    if (Code() == code) return true;
  return false;
}

// The face of a .ttc that suits the language. Noto CJK holds Japanese, Korean, Simplified and
// Traditional Chinese faces in that order.
inline int FaceOf(const std::string& path) {
  return !path.ends_with("CJK-Regular.ttc") ? 0 : Code() == "ko" ? 1 : Code() == "zh" ? 2 : Code() == "zht" ? 3 : 0;
}

// The first letter of the language's own script in its translations: a font without it is no use.
inline char32_t Probe() {
  for (const Row& row : kRows)
    for (const char32_t c : Decode(row.text[Current()]))
      if (c > 0x2FF && (c < 0x2000 || c > 0x2BFF)) return c;
  return U'a';
}

inline std::string Find(shaper::Reader& reader) {
  std::vector<std::string> paths;
  const auto windows = [&](std::initializer_list<const char*> names) {
    for (const char* name : names) paths.push_back(std::string("C:/Windows/Fonts/") + name);
  };
  const auto elsewhere = [&](std::initializer_list<const char*> names) {
    for (const char* name : names)
      for (const char* folder : {"/system/fonts/", "/usr/share/fonts/truetype/noto/", "/usr/share/fonts/noto/",
                                 "/usr/share/fonts/google-noto/", "/usr/share/fonts/truetype/dejavu/",
                                 "/usr/share/fonts/TTF/", "/usr/share/fonts/dejavu/", "/usr/share/fonts/truetype/tlwg/"})
        paths.push_back(std::string(folder) + name);
  };
  const auto cjk = [&] {
    for (const char* folder : {"/system/fonts/", "/usr/share/fonts/opentype/noto/", "/usr/share/fonts/noto-cjk/",
                               "/usr/share/fonts/google-noto-cjk/", "/usr/share/fonts/truetype/noto/"})
      paths.push_back(std::string(folder) + "NotoSansCJK-Regular.ttc");
  };
  if (Any({"ja"})) windows({"YuGothR.ttc", "meiryo.ttc", "msgothic.ttc"}), cjk();
  else if (Any({"ko"})) windows({"malgun.ttf"}), cjk();
  else if (Any({"zh"})) windows({"msyh.ttc", "simsun.ttc"}), cjk();
  else if (Any({"zht"})) windows({"msjh.ttc", "mingliu.ttc"}), cjk();
  else if (Any({"ar", "fa", "ur", "ps"})) {
    windows({"tahoma.ttf", "segoeui.ttf"});
    elsewhere({"NotoNaskhArabic-Regular.ttf", "NotoNaskhArabicUI-Regular.ttf", "NotoSansArabic-Regular.ttf", "DejaVuSans.ttf"});
  } else if (Any({"he"})) {
    windows({"segoeui.ttf", "tahoma.ttf"});
    elsewhere({"NotoSansHebrew-Regular.ttf", "DejaVuSans.ttf"});
  } else if (Any({"th"})) {
    windows({"LeelawUI.ttf", "tahoma.ttf"});
    elsewhere({"NotoSansThai-Regular.ttf", "NotoSansThaiUI-Regular.ttf", "Loma.otf", "Garuda.ttf"});
  } else if (Any({"hi", "mr"})) {
    windows({"Nirmala.ttc", "Nirmala.ttf", "mangal.ttf"});
    elsewhere({"NotoSansDevanagari-Regular.ttf", "NotoSansDevanagari-Regular.otf", "NotoSansDevanagariUI-Regular.otf"});
  } else if (Any({"bn"})) {
    windows({"Nirmala.ttc", "Nirmala.ttf", "vrinda.ttf"});
    elsewhere({"NotoSansBengali-Regular.ttf", "NotoSansBengali-Regular.otf", "NotoSansBengaliUI-Regular.otf"});
  } else if (Any({"ta"})) {
    windows({"Nirmala.ttc", "Nirmala.ttf", "latha.ttf"});
    elsewhere({"NotoSansTamil-Regular.ttf", "NotoSansTamil-Regular.otf", "NotoSansTamilUI-Regular.otf"});
  } else if (Any({"te"})) {
    windows({"Nirmala.ttc", "Nirmala.ttf", "gautami.ttf"});
    elsewhere({"NotoSansTelugu-Regular.ttf", "NotoSansTelugu-Regular.otf", "NotoSansTeluguUI-Regular.otf"});
  } else if (Any({"pa"})) {
    windows({"Nirmala.ttc", "Nirmala.ttf", "raavi.ttf"});
    elsewhere({"NotoSansGurmukhi-Regular.ttf", "NotoSansGurmukhi-Regular.otf", "NotoSansGurmukhiUI-Regular.otf"});
  } else if (Any({"gu"})) {
    windows({"Nirmala.ttc", "Nirmala.ttf", "shruti.ttf"});
    elsewhere({"NotoSansGujarati-Regular.ttf", "NotoSansGujarati-Regular.otf", "NotoSansGujaratiUI-Regular.otf"});
  } else if (Any({"kn"})) {
    windows({"Nirmala.ttc", "Nirmala.ttf", "tunga.ttf"});
    elsewhere({"NotoSansKannada-Regular.ttf", "NotoSansKannada-Regular.otf", "NotoSansKannadaUI-Regular.otf"});
  } else if (Any({"ml"})) {
    windows({"Nirmala.ttc", "Nirmala.ttf", "kartika.ttf"});
    elsewhere({"NotoSansMalayalam-Regular.ttf", "NotoSansMalayalam-Regular.otf", "NotoSansMalayalamUI-Regular.otf"});
  } else if (Any({"am"})) {
    windows({"ebrima.ttf", "nyala.ttf"});
    elsewhere({"NotoSansEthiopic-Regular.ttf", "NotoSansEthiopic-Regular.otf", "NotoSansEthiopicUI-Regular.otf"});
  } else if (Any({"my"})) {
    windows({"mmrtext.ttf"});
    elsewhere({"NotoSansMyanmar-Regular.ttf", "NotoSansMyanmar-Regular.otf", "NotoSansMyanmarUI-Regular.otf"});
  } else if (Any({"km"})) {
    windows({"LeelawUI.ttf", "khmerui.ttf"});
    elsewhere({"NotoSansKhmer-Regular.ttf", "NotoSansKhmer-Regular.otf", "NotoSansKhmerUI-Regular.otf"});
  } else if (!Any({"en", "de", "fr", "es", "it", "pt", "tr"})) {
    windows({"segoeui.ttf", "tahoma.ttf"});
    elsewhere({"Roboto-Regular.ttf", "NotoSans-Regular.ttf", "DejaVuSans.ttf"});
  }
  std::error_code error;
  // Only a font that can really be read: Dear ImGui crashes on one it cannot open.
  for (const std::string& path : paths) {
    if (!std::filesystem::exists(path, error)) continue;
    reader = shaper::Inspect(path, FaceOf(path), Probe());
    if (reader != shaper::Reader::kNone) return path;
  }
  return {};
}

struct Loaded {
  std::string path;
  ImVector<ImWchar> ranges;
  int face = 0;
  shaper::Reader reader = shaper::Reader::kNone;
};
inline Loaded& State() {
  static Loaded loaded;
  return loaded;
}

}  // namespace fonts

// Call once the language is set, before the atlas is built. A script the Guide's font cannot show at
// all falls back to English when the system has no font for it.
inline void LoadLanguageFont() {
  fonts::Loaded& loaded = fonts::State();
  loaded.path = fonts::Find(loaded.reader);
  if (loaded.path.empty()) {
    if (fonts::Any({"ja", "ko", "zh", "zht", "ar", "fa", "ur", "ps", "he", "th", "am", "hi", "mr", "bn", "ta", "te", "pa", "gu", "kn", "ml", "my", "km", "ru", "uk", "bg", "sr", "el"}))
      SetLanguage("en");
    return;
  }
  loaded.face = fonts::FaceOf(loaded.path);
  // Only the characters the translations use (plus what players may type), to keep the atlas small.
  ImFontGlyphRangesBuilder builder;
  for (const Row& row : kRows) {
    const char* text = row.text[Current()];
    builder.AddText(text);
    if (!fonts::Any({"ja", "ko", "zh", "zht", "ar", "fa", "ur", "ps", "he", "th", "am", "hi", "mr", "bn", "ta", "te", "pa", "gu", "kn", "ml", "my", "km"}))
      builder.AddText(Capitals(text, Code() == "tr").c_str());
  }
  static const ImWchar kCyrillic[] = {0x0400, 0x04FF, 0}, kGreek[] = {0x0370, 0x03FF, 0}, kHebrew[] = {0x0591, 0x05F4, 0},
                       kArabic[] = {0x0600, 0x06FF, 0xFB50, 0xFDFF, 0xFE70, 0xFEFC, 0}, kThai[] = {0x0E01, 0x0E5B, 0},
                       kDevanagari[] = {0x0900, 0x097F, 0}, kBengali[] = {0x0980, 0x09FF, 0}, kTamil[] = {0x0B80, 0x0BFF, 0},
                       kVietnamese[] = {0x1E00, 0x1EFF, 0},
                       kGurmukhi[] = {0x0A00, 0x0A7F, 0}, kGujarati[] = {0x0A80, 0x0AFF, 0}, kTelugu[] = {0x0C00, 0x0C7F, 0},
                       kKannada[] = {0x0C80, 0x0CFF, 0}, kMalayalam[] = {0x0D00, 0x0D7F, 0}, kEthiopic[] = {0x1200, 0x139F, 0},
                       kMyanmar[] = {0x1000, 0x109F, 0}, kKhmer[] = {0x1780, 0x17FF, 0};
  if (fonts::Any({"ru", "uk", "bg", "sr"})) builder.AddRanges(kCyrillic);
  if (fonts::Any({"el"})) builder.AddRanges(kGreek);
  if (fonts::Any({"he"})) builder.AddRanges(kHebrew);
  if (fonts::Any({"ar", "fa", "ur", "ps"})) builder.AddRanges(kArabic);
  if (fonts::Any({"th"})) builder.AddRanges(kThai);
  if (fonts::Any({"hi", "mr"})) builder.AddRanges(kDevanagari);
  if (fonts::Any({"bn"})) builder.AddRanges(kBengali);
  if (fonts::Any({"ta"})) builder.AddRanges(kTamil);
  if (fonts::Any({"vi"})) builder.AddRanges(kVietnamese);
  if (fonts::Any({"pa"})) builder.AddRanges(kGurmukhi);
  if (fonts::Any({"gu"})) builder.AddRanges(kGujarati);
  if (fonts::Any({"te"})) builder.AddRanges(kTelugu);
  if (fonts::Any({"kn"})) builder.AddRanges(kKannada);
  if (fonts::Any({"ml"})) builder.AddRanges(kMalayalam);
  if (fonts::Any({"am"})) builder.AddRanges(kEthiopic);
  if (fonts::Any({"my"})) builder.AddRanges(kMyanmar);
  if (fonts::Any({"km"})) builder.AddRanges(kKhmer);
  loaded.ranges.clear();
  builder.BuildRanges(&loaded.ranges);
  shaper::Load(loaded.path, loaded.face, Code());
}

// The private-use characters shaped text is made of; exclude them from every other font source.
inline constexpr ImWchar kShapedRange[] = {0xE000, 0xF8FF, 0};

// Merge the language's font into the font added last, at the same size.
inline void MergeLanguageFont(ImFontAtlas* atlas, float size) {
  fonts::Loaded& loaded = fonts::State();
  if (loaded.path.empty()) return;
  ImFontConfig extra;
  extra.MergeMode = true;
  extra.FontNo = loaded.face;
  extra.GlyphExcludeRanges = kShapedRange;  // those characters belong to the shaper
  if (loaded.reader == shaper::Reader::kImGui)
    atlas->AddFontFromFileTTF(loaded.path.c_str(), size, &extra, loaded.ranges.Data);
  else
    shaper::MergeOutlines(atlas, size, loaded.path, loaded.face);
  shaper::Merge(atlas, size);
}

}  // namespace guide_lang
