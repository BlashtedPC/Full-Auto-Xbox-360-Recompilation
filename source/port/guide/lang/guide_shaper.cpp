// See guide_shaper.h. Add this one file to the build; it compiles HarfBuzz (harfbuzz/, "Old MIT" licence,
// credit it in the game's third-party notices) as part of itself.
// HarfBuzz turns many warnings into errors for the rest of the file; keep that to its own code.
#if defined(__GNUC__)
#pragma GCC diagnostic push
#endif
#include "harfbuzz/src/harfbuzz.cc"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include <cassert>
#include <climits>
#include <cstdlib>
#include <cstring>
// Our own copy, in a namespace: imgui_internal.h declares types that stb_truetype also stubs.
namespace guide_stb {
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <imstb_truetype.h>
}  // namespace guide_stb

#include "guide_shape.h"
#include "guide_shaper.h"

namespace guide_lang::shaper {
namespace {

using namespace guide_stb;

struct Part { uint32_t glyph; int x, y; };  // font units from the cluster's pen position, y up
struct Cluster { std::vector<Part> parts; int advance = 0; };
struct Range { uint32_t first, last; };

struct State {
  std::recursive_mutex mutex;
  std::vector<unsigned char> data;
  stbtt_fontinfo info{};
  hb_font_t* font = nullptr;
  std::string code;
  std::vector<Range> script;
  bool rtl = false;
  std::vector<Cluster> clusters[2];  // [0] left to right, [1] right to left
  std::unordered_map<std::string, char32_t> known;
};
State& Get() {
  static State state;
  return state;
}

std::vector<Range> Script(std::string_view code) {
  if (code == "ar" || code == "fa" || code == "ur" || code == "ps")
    return {{0x0621, 0x065F}, {0x066E, 0x06D3}, {0x06D5, 0x06ED}, {0x06FA, 0x06FF}, {0x0750, 0x077F}};
  if (code == "th") return {{0x0E01, 0x0E5B}};
  if (code == "hi" || code == "mr") return {{0x0900, 0x097F}};
  if (code == "bn") return {{0x0980, 0x09FF}, {0x0964, 0x0965}};
  if (code == "pa") return {{0x0A00, 0x0A7F}, {0x0964, 0x0965}};
  if (code == "gu") return {{0x0A80, 0x0AFF}, {0x0964, 0x0965}};
  if (code == "ta") return {{0x0B80, 0x0BFF}};
  if (code == "te") return {{0x0C00, 0x0C7F}};
  if (code == "kn") return {{0x0C80, 0x0CFF}};
  if (code == "ml") return {{0x0D00, 0x0D7F}};
  if (code == "my") return {{0x1000, 0x109F}};
  if (code == "km") return {{0x1780, 0x17FF}};
  return {};
}

bool InScript(const State& state, char32_t c) {
  return std::any_of(state.script.begin(), state.script.end(), [c](const Range& r) { return c >= r.first && c <= r.last; });
}

const Cluster* Find(const State& state, char32_t c) {
  if (c < kFirstRtl || c >= kEnd) return nullptr;
  const bool rtl = c < kFirstLtr;
  const size_t index = c - (rtl ? kFirstRtl : kFirstLtr);
  return index < state.clusters[rtl].size() ? &state.clusters[rtl][index] : nullptr;
}

// The character for a cluster, or 0 when the private-use range is full.
char32_t Register(State& state, const Cluster& cluster) {
  std::string key(state.rtl ? "r" : "l");
  key.append(reinterpret_cast<const char*>(&cluster.advance), sizeof(cluster.advance));
  key.append(reinterpret_cast<const char*>(cluster.parts.data()), cluster.parts.size() * sizeof(Part));
  if (const auto it = state.known.find(key); it != state.known.end()) return it->second;
  const char32_t first = state.rtl ? kFirstRtl : kFirstLtr, end = state.rtl ? kFirstLtr : kEnd;
  auto& list = state.clusters[state.rtl];
  if (first + list.size() >= end) return 0;
  const char32_t c = first + char32_t(list.size());
  list.push_back(cluster);
  state.known.emplace(std::move(key), c);
  return c;
}

void ShapeRun(State& state, const char32_t* text, int length, std::string& out) {
  hb_buffer_t* buffer = hb_buffer_create();
  hb_buffer_add_utf32(buffer, reinterpret_cast<const uint32_t*>(text), length, 0, length);
  hb_buffer_set_direction(buffer, state.rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
  hb_buffer_guess_segment_properties(buffer);
  hb_buffer_set_language(buffer, hb_language_from_string(state.code.c_str(), -1));
  hb_shape(state.font, buffer, nullptr, 0);
  unsigned int count = 0;
  const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(buffer, &count);
  const hb_glyph_position_t* positions = hb_buffer_get_glyph_positions(buffer, &count);
  std::vector<char32_t> characters;
  bool full = false;
  for (unsigned int i = 0; i < count && !full;) {
    Cluster cluster;
    const uint32_t id = infos[i].cluster;
    for (; i < count && infos[i].cluster == id; ++i) {
      cluster.parts.push_back({infos[i].codepoint, cluster.advance + positions[i].x_offset, positions[i].y_offset});
      cluster.advance += positions[i].x_advance;
    }
    const char32_t c = Register(state, cluster);
    full = !c;
    characters.push_back(c);
  }
  hb_buffer_destroy(buffer);
  if (full) {
    for (int i = 0; i < length; ++i) Encode(text[i], out);
    return;
  }
  // HarfBuzz lists right-to-left clusters as drawn; guide_text.h expects typing order.
  if (state.rtl) std::reverse(characters.begin(), characters.end());
  for (const char32_t c : characters) Encode(c, out);
}

bool ContainsGlyph(ImFontAtlas*, ImFontConfig*, ImWchar codepoint) {
  State& state = Get();
  std::lock_guard lock(state.mutex);
  return Find(state, codepoint) != nullptr;
}

bool LoadGlyph(ImFontAtlas* atlas, ImFontConfig* src, ImFontBaked* baked, void*, ImWchar codepoint,
               ImFontGlyph* out_glyph, float* out_advance_x) {
  State& state = Get();
  std::lock_guard lock(state.mutex);
  const Cluster* cluster = Find(state, codepoint);
  if (!cluster) return false;
  const float layout = stbtt_ScaleForPixelHeight(&state.info, 1.0f) * baked->Size;
  if (out_advance_x) {
    *out_advance_x = cluster->advance * layout;
    return true;
  }
  out_glyph->Codepoint = codepoint;
  out_glyph->AdvanceX = cluster->advance * layout;

  const float density = src->RasterizerDensity * baked->RasterizerDensity;
  const float raster = layout * density;
  struct Placed { uint32_t glyph; int left, top, w, h; float shift_x, shift_y; };
  std::vector<Placed> placed;
  int x0 = INT_MAX, y0 = INT_MAX, x1 = INT_MIN, y1 = INT_MIN;
  for (const Part& part : cluster->parts) {
    const float x = part.x * raster, y = -part.y * raster;
    const float shift_x = x - std::floor(x), shift_y = y - std::floor(y);
    int left, top, right, bottom;
    stbtt_GetGlyphBitmapBoxSubpixel(&state.info, int(part.glyph), raster, raster, shift_x, shift_y, &left, &top, &right, &bottom);
    if (right <= left || bottom <= top) continue;
    const int px = int(std::floor(x)) + left, py = int(std::floor(y)) + top;
    placed.push_back({part.glyph, px, py, right - left, bottom - top, shift_x, shift_y});
    x0 = std::min(x0, px);
    y0 = std::min(y0, py);
    x1 = std::max(x1, px + right - left);
    y1 = std::max(y1, py + bottom - top);
  }
  if (placed.empty()) return true;  // a space or a joiner

  const int w = x1 - x0, h = y1 - y0;
  const ImFontAtlasRectId pack = ImFontAtlasPackAddRect(atlas, w, h);
  if (pack == ImFontAtlasRectId_Invalid) return false;
  ImTextureRect* r = ImFontAtlasPackGetRect(atlas, pack);
  std::vector<unsigned char> pixels(size_t(w) * h, 0), one;
  for (const Placed& p : placed) {
    one.assign(size_t(p.w) * p.h, 0);
    stbtt_MakeGlyphBitmapSubpixel(&state.info, one.data(), p.w, p.h, p.w, raster, raster, p.shift_x, p.shift_y, int(p.glyph));
    for (int row = 0; row < p.h; ++row)
      for (int column = 0; column < p.w; ++column) {
        unsigned char& to = pixels[size_t(p.top - y0 + row) * w + (p.left - x0 + column)];
        to = std::max(to, one[size_t(row) * p.w + column]);
      }
  }
  const float ascent = std::round(baked->Ascent);
  out_glyph->X0 = x0 / density;
  out_glyph->Y0 = y0 / density + ascent;
  out_glyph->X1 = (x0 + int(r->w)) / density;
  out_glyph->Y1 = (y0 + int(r->h)) / density + ascent;
  out_glyph->Visible = true;
  out_glyph->PackId = pack;
  ImFontAtlasBakedSetFontGlyphBitmap(atlas, baked, src, out_glyph, r, pixels.data(), ImTextureFormat_Alpha8, w);
  return true;
}

const ImFontLoader* Loader() {
  static ImFontLoader loader;
  loader.Name = "guide_shaper";
  loader.FontSrcContainsGlyph = ContainsGlyph;
  loader.FontBakedLoadGlyph = LoadGlyph;
  return &loader;
}

}  // namespace

bool Load(const std::string& path, int face, std::string_view code) {
  State& state = Get();
  std::lock_guard lock(state.mutex);
  if (state.font && state.code == code) return true;
  const std::vector<Range> script = Script(code);
  if (script.empty()) return false;
  std::FILE* file = std::fopen(path.c_str(), "rb");
  if (!file) return false;
  std::vector<unsigned char> data;
  unsigned char block[65536];
  for (size_t got; (got = std::fread(block, 1, sizeof(block), file)) > 0;) data.insert(data.end(), block, block + got);
  std::fclose(file);
  const int offset = data.empty() ? -1 : stbtt_GetFontOffsetForIndex(data.data(), face);
  stbtt_fontinfo info{};
  if (offset < 0 || !stbtt_InitFont(&info, data.data(), offset)) return false;
  if (state.font) hb_font_destroy(state.font);
  state.data = std::move(data);
  state.info = info;
  state.info.data = state.data.data();
  hb_blob_t* blob = hb_blob_create(reinterpret_cast<const char*>(state.data.data()), unsigned(state.data.size()),
                                   HB_MEMORY_MODE_READONLY, nullptr, nullptr);
  hb_face_t* hb = hb_face_create(blob, unsigned(face));
  state.font = hb_font_create(hb);  // positions come out in font units
  hb_face_destroy(hb);
  hb_blob_destroy(blob);
  state.code = code;
  state.script = script;
  state.rtl = code == "ar" || code == "fa" || code == "ur" || code == "ps";
  state.known.clear();
  state.clusters[0].clear();
  state.clusters[1].clear();
  return true;
}

bool Ready() {
  State& state = Get();
  std::lock_guard lock(state.mutex);
  return state.font != nullptr;
}

std::string Shape(std::string_view text) {
  State& state = Get();
  std::lock_guard lock(state.mutex);
  if (!state.font) return std::string(text);
  const std::u32string in = Decode(text);
  const auto joiner = [](char32_t c) { return c == 0x200C || c == 0x200D; };
  std::string out;
  for (size_t i = 0; i < in.size();) {
    if (!InScript(state, in[i])) {
      Encode(in[i++], out);
      continue;
    }
    size_t end = i + 1;
    while (end < in.size() && (InScript(state, in[end]) || joiner(in[end]))) ++end;
    ShapeRun(state, in.data() + i, int(end - i), out);
    i = end;
  }
  return out;
}

void Merge(ImFontAtlas* atlas, float size) {
  if (!Ready()) return;
  ImFontConfig config;
  config.MergeMode = true;
  config.SizePixels = size;
  config.FontLoader = Loader();
  atlas->AddFont(&config);
}

}  // namespace guide_lang::shaper
