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


std::vector<unsigned char> ReadFile(const std::string& path) {
  std::vector<unsigned char> data;
  if (std::FILE* file = std::fopen(path.c_str(), "rb")) {
    unsigned char block[65536];
    for (size_t got; (got = std::fread(block, 1, sizeof(block), file)) > 0;) data.insert(data.end(), block, block + got);
    std::fclose(file);
  }
  return data;
}

// A whole font read through HarfBuzz: glyphs by character, outlines in font units.
hb_font_t* OpenFont(const std::vector<unsigned char>& data, int face) {
  hb_blob_t* blob = hb_blob_create(reinterpret_cast<const char*>(data.data()), unsigned(data.size()),
                                   HB_MEMORY_MODE_DUPLICATE, nullptr, nullptr);
  hb_face_t* hb = hb_face_create(blob, unsigned(face));
  hb_font_t* font = hb_font_create(hb);
  hb_variation_t regular;  // a variable font's default can be its thinnest weight
  if (hb_variation_from_string("wght=400", -1, &regular)) hb_font_set_variations(font, &regular, 1);
  hb_face_destroy(hb);
  hb_blob_destroy(blob);
  return font;
}

using Vertices = std::vector<stbtt_vertex>;

void Add(Vertices& to, unsigned char type, float x, float y, float cx = 0, float cy = 0, float cx1 = 0, float cy1 = 0) {
  const auto unit = [](float v) { return static_cast<stbtt_vertex_type>(std::lround(v)); };
  stbtt_vertex v{};
  v.type = type;
  v.x = unit(x);
  v.y = unit(y);
  v.cx = unit(cx);
  v.cy = unit(cy);
  v.cx1 = unit(cx1);
  v.cy1 = unit(cy1);
  to.push_back(v);
}

Vertices Outline(hb_font_t* font, hb_codepoint_t glyph) {
  static hb_draw_funcs_t* funcs = [] {
    hb_draw_funcs_t* f = hb_draw_funcs_create();
    hb_draw_funcs_set_move_to_func(f, [](hb_draw_funcs_t*, void* out, hb_draw_state_t*, float x, float y, void*) {
      Add(*static_cast<Vertices*>(out), STBTT_vmove, x, y);
    }, nullptr, nullptr);
    hb_draw_funcs_set_line_to_func(f, [](hb_draw_funcs_t*, void* out, hb_draw_state_t*, float x, float y, void*) {
      Add(*static_cast<Vertices*>(out), STBTT_vline, x, y);
    }, nullptr, nullptr);
    hb_draw_funcs_set_quadratic_to_func(f, [](hb_draw_funcs_t*, void* out, hb_draw_state_t*, float cx, float cy,
                                              float x, float y, void*) {
      Add(*static_cast<Vertices*>(out), STBTT_vcurve, x, y, cx, cy);
    }, nullptr, nullptr);
    hb_draw_funcs_set_cubic_to_func(f, [](hb_draw_funcs_t*, void* out, hb_draw_state_t*, float cx, float cy,
                                          float cx1, float cy1, float x, float y, void*) {
      Add(*static_cast<Vertices*>(out), STBTT_vcubic, x, y, cx, cy, cx1, cy1);
    }, nullptr, nullptr);
    return f;
  }();
  Vertices out;
  hb_font_draw_glyph(font, glyph, funcs, &out);
  return out;
}

struct Outlines {
  std::recursive_mutex mutex;
  hb_font_t* font = nullptr;
  std::string key;
  float height = 1;  // ascender to descender, in font units
};
Outlines& GetOutlines() {
  static Outlines outlines;
  return outlines;
}

bool OutlineContains(ImFontAtlas*, ImFontConfig*, ImWchar codepoint) {
  Outlines& o = GetOutlines();
  std::lock_guard lock(o.mutex);
  hb_codepoint_t glyph = 0;
  return o.font && (codepoint < kFirstRtl || codepoint >= kEnd) && hb_font_get_nominal_glyph(o.font, codepoint, &glyph);
}

bool OutlineLoad(ImFontAtlas* atlas, ImFontConfig* src, ImFontBaked* baked, void*, ImWchar codepoint,
                 ImFontGlyph* out_glyph, float* out_advance_x) {
  Outlines& o = GetOutlines();
  std::lock_guard lock(o.mutex);
  hb_codepoint_t glyph = 0;
  if (!o.font || !hb_font_get_nominal_glyph(o.font, codepoint, &glyph)) return false;
  const float layout = baked->Size / o.height;
  const float advance = hb_font_get_glyph_h_advance(o.font, glyph) * layout;
  if (out_advance_x) {
    *out_advance_x = advance;
    return true;
  }
  out_glyph->Codepoint = codepoint;
  out_glyph->AdvanceX = advance;
  Vertices vertices = Outline(o.font, glyph);
  if (vertices.empty()) return true;  // a space
  int low_x = INT_MAX, low_y = INT_MAX, high_x = INT_MIN, high_y = INT_MIN;
  const auto include = [&](int x, int y) {
    low_x = std::min(low_x, x);
    low_y = std::min(low_y, y);
    high_x = std::max(high_x, x);
    high_y = std::max(high_y, y);
  };
  for (const stbtt_vertex& v : vertices) {
    include(v.x, v.y);
    if (v.type == STBTT_vcurve || v.type == STBTT_vcubic) include(v.cx, v.cy);
    if (v.type == STBTT_vcubic) include(v.cx1, v.cy1);
  }
  const float density = src->RasterizerDensity * baked->RasterizerDensity;
  const float raster = layout * density;
  const int left = int(std::floor(low_x * raster)), top = int(std::floor(-high_y * raster));
  const int w = int(std::ceil(high_x * raster)) - left, h = int(std::ceil(-low_y * raster)) - top;
  if (w <= 0 || h <= 0) return true;
  const ImFontAtlasRectId pack = ImFontAtlasPackAddRect(atlas, w, h);
  if (pack == ImFontAtlasRectId_Invalid) return false;
  ImTextureRect* r = ImFontAtlasPackGetRect(atlas, pack);
  std::vector<unsigned char> pixels(size_t(w) * h, 0);
  stbtt__bitmap bitmap{w, h, w, pixels.data()};
  stbtt_Rasterize(&bitmap, 0.35f, vertices.data(), int(vertices.size()), raster, raster, 0, 0, left, top, 1, nullptr);
  const float ascent = std::round(baked->Ascent);
  out_glyph->X0 = left / density;
  out_glyph->Y0 = top / density + ascent;
  out_glyph->X1 = (left + int(r->w)) / density;
  out_glyph->Y1 = (top + int(r->h)) / density + ascent;
  out_glyph->Visible = true;
  out_glyph->PackId = pack;
  ImFontAtlasBakedSetFontGlyphBitmap(atlas, baked, src, out_glyph, r, pixels.data(), ImTextureFormat_Alpha8, w);
  return true;
}

const ImFontLoader* OutlineLoader() {
  static ImFontLoader loader;
  loader.Name = "guide_outlines";
  loader.FontSrcContainsGlyph = OutlineContains;
  loader.FontBakedLoadGlyph = OutlineLoad;
  return &loader;
}

}  // namespace

Reader Inspect(const std::string& path, int face, char32_t probe) {
  const std::vector<unsigned char> data = ReadFile(path);
  if (data.size() < 12) return Reader::kNone;
  const int offset = stbtt_GetFontOffsetForIndex(data.data(), face);
  stbtt_fontinfo info{};
  if (offset >= 0 && stbtt_InitFont(&info, data.data(), offset))
    return stbtt_FindGlyphIndex(&info, int(probe)) ? Reader::kImGui : Reader::kNone;
  hb_font_t* font = OpenFont(data, face);
  hb_codepoint_t glyph = 0;
  const bool drawable = hb_font_get_nominal_glyph(font, probe, &glyph) && !Outline(font, glyph).empty();
  hb_font_destroy(font);
  return drawable ? Reader::kOutlines : Reader::kNone;
}

void MergeOutlines(ImFontAtlas* atlas, float size, const std::string& path, int face) {
  Outlines& o = GetOutlines();
  {
    std::lock_guard lock(o.mutex);
    const std::string key = path + '#' + std::to_string(face);
    if (o.key != key) {
      const std::vector<unsigned char> data = ReadFile(path);
      if (data.empty()) return;
      if (o.font) hb_font_destroy(o.font);
      o.font = OpenFont(data, face);
      hb_font_extents_t extents{};
      hb_font_get_h_extents(o.font, &extents);
      o.height = std::max(1.0f, float(extents.ascender - extents.descender));
      o.key = key;
    }
  }
  ImFontConfig config;
  config.MergeMode = true;
  config.SizePixels = size;
  config.FontLoader = OutlineLoader();
  atlas->AddFont(&config);
}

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
