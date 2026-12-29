// Right-to-left ordering and capitals for translated text. Joining and stacking letters is
// guide_shaper.h's job. Visual() puts one line into left-to-right drawing order.
#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace guide_lang {

inline std::u32string Decode(std::string_view text) {
  std::u32string out;
  for (size_t i = 0; i < text.size();) {
    const auto c = static_cast<unsigned char>(text[i]);
    const int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
    char32_t value = n == 1 ? c : c & (0x7F >> n);
    for (int k = 1; k < n && i + k < text.size(); ++k) value = (value << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3F);
    out.push_back(value);
    i += n;
  }
  return out;
}

inline void Encode(char32_t c, std::string& out) {
  if (c < 0x80) {
    out += char(c);
  } else if (c < 0x800) {
    out += char(0xC0 | (c >> 6)); out += char(0x80 | (c & 0x3F));
  } else if (c < 0x10000) {
    out += char(0xE0 | (c >> 12)); out += char(0x80 | ((c >> 6) & 0x3F)); out += char(0x80 | (c & 0x3F));
  } else {
    out += char(0xF0 | (c >> 18)); out += char(0x80 | ((c >> 12) & 0x3F)); out += char(0x80 | ((c >> 6) & 0x3F));
        out += char(0x80 | (c & 0x3F));
  }
}

// Scripts whose letters join or stack, so they can't be drawn one at a time with extra spacing:
// Hebrew, Arabic (and its presentation forms), the Indic scripts, Thai, Burmese and Khmer.
inline bool WholeWords(std::string_view text) {
  for (char32_t c : Decode(text))
    if ((c >= 0x0590 && c <= 0x06FF) || (c >= 0x0900 && c <= 0x0DFF) || (c >= 0x1000 && c <= 0x109F) || (c >= 0x1780 && c <= 0x17FF) || (c >= 0x0E00 && c <= 0x0E7F) ||
        (c >= 0xE000 && c <= 0xF8FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFF))
      return true;
  return false;
}

namespace arabic {

inline bool Letter(char32_t c) {
  return (c >= 0xE000 && c < 0xE800) ||  // shaped right-to-left clusters (guide_shaper.h)
         (c >= 0x0590 && c <= 0x06FF && !(c >= 0x0660 && c <= 0x0669) && !(c >= 0x06F0 && c <= 0x06F9)) ||
         (c >= 0xFB1D && c < 0xFEFF);
}

}  // namespace arabic

inline bool HasArabic(std::string_view text) {
  for (size_t i = 0; i + 1 < text.size(); ++i) {
    const auto c = static_cast<unsigned char>(text[i]);
    const auto next = static_cast<unsigned char>(text[i + 1]);
    // UTF-8 leads for Hebrew, U+0600..U+06FF and the presentation forms (not the full-width punctuation
    // after them).
    if ((c >= 0xD6 && c <= 0xDB) || (c == 0xEE && next < 0xA0) || (c == 0xEF && ((next >= 0xAD && next <= 0xB7) || (next >= 0xB9 && next <= 0xBB)))) return true;
  }
  return false;
}

// One line, right-to-left base direction: Latin words and numbers keep their own order.
inline std::string Visual(std::string_view text) {
  const std::u32string in = Decode(text);
  const size_t n = in.size();
  std::vector<int> side(n, 0);  // 1 left-to-right, 2 right-to-left, 0 neutral
  for (size_t i = 0; i < n; ++i) {
    const char32_t c = in[i];
    if (arabic::Letter(c)) side[i] = 2;
    else if ((c < 0x80 && std::isalnum(int(c))) || (c >= 0xC0 && c < 0x0590) || (c >= 0x0660 && c <= 0x0669) || (c >= 0x06F0 && c <= 0x06F9)) side[i] = 1;
  }
  for (size_t i = 0; i < n;) {
    if (side[i]) {
      ++i;
      continue;
    }
    size_t end = i;
    while (end < n && !side[end]) ++end;
    const int value = i > 0 && end < n && side[i - 1] == 1 && side[end] == 1 ? 1 : 2;
    for (; i < end; ++i) side[i] = value;
  }
  std::string out;
  for (size_t end = n; end > 0;) {
    size_t start = end - 1;
    while (start > 0 && side[start - 1] == side[end - 1]) --start;
    if (side[start] == 1) {
      for (size_t i = start; i < end; ++i) Encode(in[i], out);
    } else {
      for (size_t i = end; i > start; --i) {
        char32_t c = in[i - 1];
        c = c == '(' ? ')' : c == ')' ? '(' : c == '[' ? ']' : c == ']' ? '[' : c == 0xAB ? 0xBB : c == 0xBB ? 0xAB : c;
        Encode(c, out);
      }
    }
    end = start;
  }
  return out;
}

// Capitals for the scripts the translations use. Turkish has a dotted and a dotless i.
inline std::string Capitals(std::string_view text, bool turkish) {
  std::string out;
  for (char32_t c : Decode(text)) {
    if (turkish && c == 'i') c = 0x130;
    else if (c >= 'a' && c <= 'z') c -= 32;
    else if (c >= 0xE0 && c <= 0xFE && c != 0xF7) c -= 32;
    else if (c == 0x131) c = 'I';
    else if (((c >= 0x101 && c <= 0x137) || (c >= 0x14B && c <= 0x177)) && (c & 1)) c -= 1;
    else if (c == 0x1A1 || c == 0x1B0) c -= 1;
    else if (c >= 0x1E01 && c <= 0x1EF9 && (c & 1)) c -= 1;
    else if (((c >= 0x13A && c <= 0x148) || (c >= 0x17A && c <= 0x17E)) && !(c & 1)) c -= 1;
    else if (c >= 0x201 && c <= 0x21F && (c & 1)) c -= 1;
    else if (c == 0x3AC) c = 0x391;  // Greek capitals drop the accent
    else if (c >= 0x3AD && c <= 0x3AF) c = c == 0x3AD ? 0x395 : c == 0x3AE ? 0x397 : 0x399;
    else if (c == 0x3CC) c = 0x39F;
    else if (c == 0x3CD) c = 0x3A5;
    else if (c == 0x3CE) c = 0x3A9;
    else if (c == 0x3C2) c = 0x3A3;
    else if (c >= 0x3B1 && c <= 0x3CB) c -= 32;
    else if (c >= 0x430 && c <= 0x44F) c -= 32;
    else if (c >= 0x450 && c <= 0x45F) c -= 80;
    else if (c >= 0x491 && c <= 0x4FF && (c & 1)) c -= 1;
    Encode(c, out);
  }
  return out;
}

}  // namespace guide_lang
