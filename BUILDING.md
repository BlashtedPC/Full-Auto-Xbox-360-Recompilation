# Building Full Auto v0.5.0 from source (Windows)

This source tree contains the ordinary port/code/config/script files of the v0.5.0 Windows beta, the original C# preparer, SDK source overlays and lineage, and the source-reconstruction program. You need your own compatible original game and appropriate title update. Do not add them to Git.

## Prerequisites

- Windows 64-bit with Python 3, Git, and the Windows .NET Framework C# compiler (`%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe`).
- The documented Visual Studio Build Tools / Windows SDK and supported CMake/Ninja/Clang (existing setup preflight checks these; respect the install requirements in the release instructions).
- The exact [v0.5.0 Windows release toolchain package](https://github.com/BlashtedPC/Full-Auto-Xbox-360-Recompilation/releases/tag/v0.5.0). The source preparation script checks the complete ZIP SHA-256 (`f98cbd80f6dfaf01099adb45a978c24f5f9a1afe4e7774408a362c459c32ded0`) and uses it only for 32 exact SDK toolchain binaries. All port source files come from this Git tree; the preparer compiles from C# source, not an opaque launcher executable. Public dependency pins and full source correspondence notes are in `sdk-source` and `THIRD_PARTY_NOTICES.md`.

From the repository root in PowerShell (replace both paths):

```powershell
py -3 .\source-tools\materialize.py --sdk-package "C:\Downloads\FullAuto-v0.5.0-Windows-x64.zip" --out "C:\FullAuto-source-build"
```

The output directory must not already exist. The script validates normal source file identities, restores the pinned RexLiveless source dependency and the exact four reference images, applies our two source patches, generates the Guide include, rebuilds the original preparer from source, reconstructs the 1,405-file tools layout and recalculates its build revision. If building without network after preparing the pinned dependency checkout yourself, use `--rex-cache` to point to that exact upstream tree. The script fetches only exact locked source/font/icon dependency files, not game data. It refuses mismatched inputs and does not modify existing installations.

Run `Start Full Auto.cmd` in the created folder and follow the normal setup flow with your own game and title update. The setup generates game code and compiles it locally. Never commit that generated game code, disc, XEX, update media, save or cache. The corrected candidate manifests declare `start.opens: "game"` and omit the redundant one-choice frame-rate selector, while the runtime retains its hard 30 FPS cap. `--straight-to-game` explicitly requests that validated candidate. The existing Play wrapper already uses `--play`, but verify one-click Ready-to-Play on the candidate's exact packaged build before publishing. The existing v0.5.0 release is unchanged.

## SDK corresponding source

`./sdk-source/source-snapshots.json` points to exact upstream ReXGlue, FFmpeg and libmspack revisions. `sdk-source/prior-runtime-overlays` contains the earlier complete source overlay baseline from the companion licensing package; `sdk-source/current-verified-renderer-source`, `current-renderer-lineage`, and `current-build-evidence` provide the current selected renderer source and subsequent patches. The exact official v0.5.0 SDK dependency binaries are pinned by the tools package and each file identity. The repository provides ordinary source files for the modifications; a fresh full SDK-only binary-from-source rebuild is not claimed. Keep the corresponding source snapshots, notices and applicable LGPL relink material available with the release's `Windows.Licensing.zip`.

The source preparation test reconstructed the full 1,405-file release layout from this source and the locked dependencies, with a newly compiled preparer. Its original PE image was reproduced apart from compiler-generated timestamp and GUID values. This is a source-layout/compilation proof, not a claim that every PC or renderer is tested.
