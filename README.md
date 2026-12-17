<h1 align="center">Full Auto (2006) Xbox 360 Recompilation (Beta)</h1>

<p align="center">
<img src="https://github.com/BlashtedPC/Full-Auto-Xbox-360-Recompilation/blob/main/Full%20Auto%20Title%20Image.jpg?raw=true" alt="Full Auto Title Image" width="200">
</p>

<h1 align="center">Twenty years later, Full Auto is back.</h1>

<p align="center">
  Originally developed by Pseudo Interactive, the Xbox 360 destructive racing classic Full Auto (2006) returns as a native PC experience.
</p>

---

<h2 align="center">RexLiveless, Multiplayer, Leaderboards, and Achievements</h2>

- The **RexLiveless Guide** brings back customizable profiles and gamerpics, friends lists, messaging, notifications, game invites, auto sign-in, and customizable Guide themes. Open **Friends** and **Achievements** directly from Full Auto’s menus or via the Guide. Press the tilde key (`~`) or your controller’s **Guide** button to open the **RexLiveless Guide**. You can change the keyboard shortcut in **Keyboard & Mouse → RexLiveless Guide**.
- Play against AI on your local PC in solo mode, race up to 8 players online through online matchmaking, create your own match, or join a ranked lobby.
- Revisit players from your online matches under **Social → Recent Players**. Open **Games & Apps → Progression** to see your level, ranked placement when available, match record, and achievement progress.
- Compare scores with friends and see where you rank on the worldwide leaderboards through RexLiveless and RecompLauncher integration.
- Unlock the original Full Auto achievements through RexLiveless and RecompLauncher.

<h2 align="center">Controls, Accessibility, and Graphics</h2>

- Play with a compatible controller or use the keyboard and mouse to participate in races. Remap keyboard controls inspired by modern racers in the game settings.
- Race with your own compatible steering wheel and experience immersive force feedback for a more authentic driving experience.
- Prompts switch automatically between your current keybinds and **Xbox, PlayStation, or Nintendo Switch** button icons.
- Fine-tune the picture with full screen and windowed modes, DX12 and Vulkan rendering, standard FXAA, anisotropic filtering, VSync, variable refresh rate, resolutions up to 8K, and proper 60 FPS support.
- Enable HDR in the game settings, with adjustable HDR brightness and automatic SDR fallback.
- Color-vision options include settings for deuteranopia, protanopia, and tritanopia. Mono audio and high contrast modes have been added as well.

<h2 align="center">Miscellaneous Additions</h2>

- See the message of the day on the main menu to stay up to date with the latest.
- Check the **Active Matches** count above the message of the day. It includes waiting unranked and ranked lobbies and games in progress.
- Check the local clock and FPS counter in the top-right corner. The FPS counter is on by default; turn it off under **RexLiveless Guide → Settings → Game Settings → Show FPS**.
- Back up supported saves and settings with RecompLauncher Cloud Saves.
- Install through RecompLauncher Easy Setup for the easiest flow while Copy Verification checks that your Full Auto game file is compatible, or install via the standalone option.

----------------------------------------------------------------------------------------------------------------------------------------------------------------------------

<h2 align="center">Requirements</h2>

<p align="center">
  <strong>Supported platforms</strong>
</p>

<p align="center">
  <strong>Windows:</strong> Windows 10 (64-bit) or later recommended.
</p>

<p align="center">
  <strong>Recommended free space for setup</strong>
</p>

<p align="center">
  <strong>Windows:</strong> Allow 12 GB of free space if the build tools are already installed, or 30 GB if setup needs to install Visual Studio Build Tools and the Windows SDK. Allow another 8 GB if you keep your Full Auto ISO and Title Update 1 on the same drive.
</p>

<p align="center">
  <strong>What you need to install</strong>
</p>

<p align="center">
  Your own legally acquired Xbox 360 copy of Full Auto and the Title Update #1 file.
</p>

<p align="center">
  <strong>Windows:</strong> RecompLauncher (recommended) or the standalone ZIP from the Releases section.
</p>

<p align="center"><em>Support for macOS, iOS, and Roku is not planned. I'm focusing on platforms that give players more freedom to build, install, and run Full Auto on their own terms, not platforms that restrict your technical freedoms.</em></p>

----------------------------------------------------------------------------------------------------------------------------------------------------------------------------

<h1 align="center">Recommended Installation via RecompLauncher</h1>

<p align="center">
Install via RecompLauncher's Catalog via Easy Setup. Just search for Full Auto (Xbox 360) in the Catalog, click Install, then click Easy Setup, then select the game file and the update file from your local folder. The build process will automatically download and install any missing tools on your local machine (CMake, Ninja, LLVM/Clang, C++ Tools, SDK, etc.) so you do not have to! Once that is done, any of my recompilation projects in the future will install even quicker on your machine! Done!
</p>

<p align="center"><a href="https://recomplauncher.com/game/full-auto-xbox-360-recompilation"><strong>View Full Auto on RecompLauncher</strong></a></p>

-------------------

<p align="center"><strong>Standalone Installation for Windows:</strong></p>

<p align="center">
If you want to play without RecompLauncher, download the latest Windows ZIP from Releases and extract it. Open the extracted folder, double-click <code>Start Full Auto.cmd</code>, and select your own Xbox 360 Full Auto game file and Title Update #1. If any required build tools are missing, setup will ask whether to install them. Once Full Auto finishes building, click <strong>OK</strong> to play. For future sessions, use the <strong>Full Auto (2006)</strong> desktop shortcut that setup creates, or double-click <code>Start Full Auto.cmd</code> again. Both launch Full Auto and handle standalone updates. Keep the extracted folder in place so the shortcut can find it. To edit the game settings for a standalone install, run <code>Full Auto Settings.cmd</code> from your install folder or click the desktop shortcut the install created for you. You should have two desktop shortcuts ready to go: one for the game, one for the settings. <code>Windows.Licensing.zip</code> isn’t needed to install or play.
</p>

----------------------------------------------------------------------------------------------------------------------------------------------------------------------------

<h3 align="center">Where to find error logs for troubleshooting</h3>

<p align="center">
  <strong>RecompLauncher:</strong> Open Full Auto’s settings in RecompLauncher and click <strong>Open Logs Folder</strong>. Attach <code>full_auto.log</code>. If <strong>Easy Setup</strong> failed before the game launched, click <strong>Open Full Log</strong> on the error screen instead.
</p>

<p align="center">
  <strong>Standalone on Windows:</strong> Paste <code>%LOCALAPPDATA%\Full-Auto-Recomp-version\bin\logs</code> into File Explorer, replacing <code>version</code> with the version you originally installed, for example, <code>1.3.2</code>. Attach the newest <code>full_auto*.log</code>. If Full Auto installed a standalone update, look in <code>.standalone-updates</code> under that same install folder, then open the newest installed version’s <code>prepared\bin\logs</code> folder. For update failures, attach <code>update.log</code> from <code>.standalone-updates</code>.
</p>

<p align="center">
If you encounter any issues or bugs, please raise an issue on the Issues tab with appropriate information, Full Auto version, and log data. Please redact any personal information if desired. Please ensure you check the Issues list for known issues before leaving feedback or filing a new issue.
</p>

<p align="center"><a href="https://github.com/BlashtedPC/Full-Auto-Xbox-360-Recompilation/issues"><strong>Raise Issue Here</strong></a></p>

----------------------------------------------------------------------------------------------------------------------------------------------------------------------------

<p align="center"><strong>LEGAL NOTICE</strong></p>

<p align="center">
This is an independent, noncommercial, fan-made research project created with the help of Codex AI tools. It is not affiliated with or endorsed by Microsoft Corporation, Xbox, SEGA, or Pseudo Interactive, and it is not endorsed by the ReXGlue, RexLiveless, or RecompLauncher teams. This independent fan project is not affiliated with or endorsed by the developers or maintainers of the third-party tools it uses, including CMake, Ninja, LLVM/Clang, FFmpeg, Python, Microsoft’s Visual Studio Build Tools and Windows SDK, and any other third-party build tools used by the project. All trademarks are property of their respective owners. See <code>Windows.Licensing.zip</code> for details regarding licensing for Windows-related dependencies.
</p>

<p align="center">
This project does not distribute proprietary Full Auto game files, updates, code, or DLC. You must provide your own lawfully acquired copy of Full Auto for Xbox 360 and the required Title Update #1 file. Do not redistribute proprietary Full Auto content unless you have permission from the applicable rights holder or are otherwise permitted by law. This project is available free of charge and does not accept donations or sponsorships.
</p>

<p align="center">
This project does not connect to Xbox Live. Certain online features rely on services independently operated by the RexLiveless project. Use of these services is optional and at your own risk. This project is provided “as is,” without warranty. By using it, you acknowledge that you do so at your own risk. To the extent permitted by applicable law, the project creator is not liable for any loss, damage, or harm arising from its use.
</p>

---

<p align="center"><strong>Check out my other recompilation projects!</strong></p>
<p align="center">- https://github.com/BlashtedPC/The-Outfit-Xbox-360-Recompilation</p>
<p align="center">- https://github.com/BlashtedPC/Call-of-Duty-3-Xbox-360-Recompilation</p>
<p align="center">- https://github.com/BlashtedPC/Uno-2006-Xbox-360-Recompilation</p>
<p align="center">- https://github.com/BlashtedPC/Tom-Clancys-Ghost-Recon-Advanced-Warfighter-Xbox-360-Recompilation</p>
<p align="center">- https://github.com/BlashtedPC/Heavy-Weapon-Xbox-360-Recompilation</p>
