# Building Full Auto v1.1.1 from source (Windows)

This folder holds the port source, build scripts, the preparer's C# source and the SDK source changes. It contains no game files, updates, generated game code or compiled title. You need your own compatible original game and Title Update 1.

## Prerequisites

- Windows 64-bit with Python 3, Git and the Windows .NET Framework C# compiler.
- Visual Studio Build Tools, Windows SDK, CMake, Ninja and Clang (setup checks these).
- The exact [v1.1.1 Windows ZIP](https://github.com/BlashtedPC/Full-Auto-Xbox-360-Recompilation/releases/tag/v1.1.1) (SHA-256 `58f34c67d0144c1fe966d196bbeb2235a527345bed256e59ba6d5524e33d2ddc`), used only for the pinned SDK, Discord runtime and VR helper binaries.

From this folder in PowerShell (replace both paths):

```powershell
py -3 .\source-tools\materialize.py --sdk-package "C:\Downloads\FullAuto-v1.1.1-Windows-x64.zip" --out "C:\FullAuto-source-build"
```

The output folder must not exist. The script checks every source file, restores the pinned RexLiveless sources and applies the two patches in `patches/`, rebuilds the preparer from C#, and recalculates the build revision. Then run `Start Full Auto.cmd` in the new folder.

## SDK source

`sdk-source/source-snapshots.json` pins the upstream ReXGlue, FFmpeg and libmspack revisions; `sdk-source/overlays` holds the modified ReXGlue 0.16.0 files, and `sdk-source/xenos-0.16-port` holds the Full Auto renderer changes built into `rexgpu-xenos-d3d12.dll` and `rexgpu-xenos-vulkan.dll` (these take precedence). The full matching source and relink material are in the release's `Licensing.Windows.zip`. A full SDK-only rebuild from this folder is not claimed. The Discord bridge source is in `source-tools/discord-bridge`.

Never commit game data, generated translated sources, build outputs, saves, credentials or caches.
