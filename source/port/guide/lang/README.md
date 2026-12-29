# RexLiveless Guide translations

The Guide and its on-screen panels in 60 languages (English plus 59). The folder is self-contained:
copy it whole into another recomp.

The translations were written by Claude and have not been checked by native speakers. Amharic, Hausa,
Javanese, Burmese, Khmer and Pashto are the ones most likely to read badly.

## Codes (the table's columns)
en ja de fr es it ko pt zh tr vi ru ar th pl zht id nl hi sv cs uk da nb fi hu ro el he fa bn ms fil sk
bg hr sr ur ta lt lv et sl ca is mr af te pa gu kn ml sw am ha my km jv ps uz

## Files
| File | What it is |
| --- | --- |
| `guide_lang.h` | `SetLanguage`, `SystemCode`, `XboxLanguage`, `Tr` (translate, then shape) |
| `guide_text.h` | `guide_lang::AddText`: use instead of `ImDrawList::AddText` (right-to-left order) |
| `guide_fonts.h` | system font for each language, glyph ranges, names shown in the Language setting |
| `guide_shape.h` | right-to-left order, capitals |
| `guide_shaper.h`, `guide_shaper.cpp` | text shaping: joined and stacked letters. **Add the .cpp to the build** |
| `harfbuzz/` | HarfBuzz 15.2.0, the parts `guide_shaper.cpp` compiles. Licence: `harfbuzz/COPYING` |
| `guide_lang.tsv` | the translations, one row per English string |
| `guide_lang_table.inc`, `guide_lang_codes.inc` | written by `python make_table.py`; do not edit |
| `coverage.py` | `python coverage.py FILE...` lists strings in the source that the table lacks |

## Adding it to another recomp
Needs Dear ImGui 1.92 or later (the renderer must support dynamic textures) and C++20. UNO's files show
each step.

1. Copy this folder to `thirdparty/rexglue_guide/lang`, with the matching `rexglue_guide/src`. Add
   `lang/guide_shaper.cpp` to the build (every platform's source list) and HarfBuzz's licence to the
   game's third-party notices.
2. Add a `language` setting (default `system`) and a Language row in the Guide's Display settings
   (`uno_guide_settings015.h`; it needs a restart).
3. At startup, before the Guide fonts are built: take the player's choice, or `SystemCode()` of the
   system's first preferred locale, call `SetLanguage(code)`, and give the game `XboxLanguage()` as
   `kernel.user_language` (`title_app015.cpp`).
4. Fonts (`rexglue_guide/src/ui.cpp`): call `LoadLanguageFont()` before building the atlas, use
   `kBaseRanges` for the Guide's own fonts, set their `GlyphExcludeRanges = kShapedRange`, and call
   `MergeLanguageFont()` after adding each one.
5. Pass every visible string through `Tr()` where it is measured **and** drawn, and draw it with
   `guide_lang::AddText`. For capitals use `TrCapitals()`; draw word by word only when `WholeWords()`
   is false. Game-side panels outside `rexglue_guide` need the same (`uno_main_menu.cpp`).
6. Add the game's own strings to `guide_lang.tsv` (`{}` is a name or other text, `{#}` a number; a
   translation keeps the same number of holes) and run `python make_table.py`. Run `coverage.py` to
   find what was missed.

Not translated on purpose: welcome message, message of the day, daily ticker and credits. The game's
own text follows the setting only where the game ships that language.

## Fonts
Nothing is bundled; each language uses a font already on the system (Windows: Nirmala for the Indian
scripts, Ebrima, Myanmar Text, Leelawadee; Android and Linux: Noto). If a non-Latin script has no font,
the Guide falls back to English.

## Text shaping
Arabic, Persian, Urdu, Pashto, Thai, Hindi, Marathi, Bengali, Punjabi, Gujarati, Tamil, Telugu, Kannada,
Malayalam, Burmese and Khmer are shaped by HarfBuzz with the same system font that draws them. Each
cluster (a letter with its marks, or a syllable) becomes one private-use character (U+E000-U+F8FF) that
`guide_shaper.cpp` draws into the font atlas, so measuring, wrapping and clipping need no changes. Text
drawn with a font that did not get `MergeLanguageFont()` shows those characters as missing.
