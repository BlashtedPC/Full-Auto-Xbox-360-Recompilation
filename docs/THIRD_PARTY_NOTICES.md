# Third-party sources and notices

- ReXGlue SDK (BSD-3-Clause): https://github.com/rexglue/rexglue-sdk/tree/0a5135fadf3befbf7782a7417cef68c730c5b443 . Retain upstream license and notices. Exact source correspondence and modifications: `source/sdk-source/`.
- FFmpeg and libmspack: see `source/sdk-source/source-snapshots.json`, `source/tools/sdk/licenses`, and the v0.5.0 `Windows.Licensing.zip` for corresponding source and licensing/relink information.
- RexLiveless: https://github.com/SolarCookies/RexLiveless/tree/885cab97685306890e28e174b33371b2453895a4 . Its README documents submodule integration. Unchanged upstream code/font/icon dependencies are referenced by exact blob identities, rather than republished here. The included two source patches and new local header describe our changes; the bootstrap restores exact dependencies and regenerates the four Guide icon include entries from the pinned upstream. The upstream repository has no detected explicit license, so no new redistribution permission for its own contents is asserted.
- RecompAchievements, cJSON, rcheevos and other bundled components: preserve their existing files and upstream licenses under `source/port/thirdparty` and SDK notices.
- Kenney Input Prompts (CC0): `source/port/guide/LICENSE.kenney-input-prompts.txt`, `source/port/guide/art/LICENSE.prompt-art.txt`, `source/tools/prompt-art/LICENSE.txt`. The prompt image data and generated Steam glyphs match the released CC0 prompt collection.
- Guide gamerpics 0-8: by u/EKAJ13.
- Selawik font (SIL Open Font License), used by the Guide: from RexLiveless, `assets/fonts/OFL.txt`.
- Country flags: public-domain Flagpedia icons, https://flagpedia.net/download/icons ; exact atlas attribution in `docs/third-party-notices/UNO-Country-Flags.txt`.
- Title-specific cosmetic reward previews: project-created artwork/source and the exact local rendered preview; `source/source-art/` includes the source design files and generator evidence.

No license is assigned to the original game or its assets. This document does not grant a new license for portions of the project authored by BlashtedPC; all original third-party terms apply. No original game data, disc images, XEX files, keys, or player saves belong in this repository. The owner can place a separate project license at the root if desired.

## HarfBuzz

Text shaping in the Guide uses HarfBuzz 15.2.0 under the "Old MIT" license: `source/port/guide/lang/harfbuzz/COPYING`.

## Voice chat

Voice chat (from the next release) uses Opus 1.6.1 (BSD, `source/port/guide/voice_dsp/libs/opus/COPYING`), WebRTC audio processing 2.1 (BSD, with its patent grant: `source/port/guide/voice_dsp/libs/webrtc/COPYING`, `webrtc/LICENSE` and `webrtc/PATENTS` there) and Abseil 20240722.0 (Apache 2.0, `source/port/guide/voice_dsp/libs/abseil-cpp/LICENSE`).

## XexTool

The Windows download includes Team Resurgent's XexTool (https://github.com/Team-Resurgent/XexTool), GPL v3 as stated by its README; source at that link.
