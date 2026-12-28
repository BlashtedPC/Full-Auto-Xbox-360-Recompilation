using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Security.Cryptography;

internal static class FullAutoPrepare
{
    private const string SetupVersion = "full-auto-534507D5-1D5F3880-tu1-local-beta-1";
    private const string ReadyFile = FullAutoBuildRevision.ReadyFile;

    private static int Main(string[] args)
    {
        try
        {
            var options = ReadOptions(args);
            string revision = FullAutoBuildRevision.ReadRelease(AppDomain.CurrentDomain.BaseDirectory);
            string output = Path.GetFullPath(Required(options, "out"));
            string parent = Path.GetDirectoryName(output);
            if (string.IsNullOrEmpty(parent))
                throw new ArgumentException("The output must be a folder below the drive root.");
            if (options.ContainsKey("check-ready"))
                return IsReady(output, revision) ? 0 : 1;
            if (options.ContainsKey("play"))
                {
                string data = Environment.GetEnvironmentVariable("FULL_AUTO_STANDALONE_DATA");
                return Play(output, string.IsNullOrWhiteSpace(data) ? parent : Path.GetFullPath(data), revision);
            }

            // Legacy Framework APIs retain MAX_PATH even with long paths enabled.
            // Guard known marker/backup limits before touching an install/lock.
            if (!IsReady(output, revision)) CheckSetupPathLengths(output);

            Directory.CreateDirectory(parent);
            if (!FullAutoBuildRevision.RealDirectory(parent))
                throw new IOException("Choose a local setup folder, not a redirected folder.");
            string installLock = output + ".lock";
            if (File.Exists(installLock) && (File.GetAttributes(installLock) & FileAttributes.ReparsePoint) != 0)
                throw new IOException("Setup cannot use a redirected lock file.");
            using (File.Open(installLock, FileMode.OpenOrCreate, FileAccess.Write, FileShare.None))
                Prepare(output, options, revision);
            return 0;
        }
        catch (PathTooLongException)
        {
            Console.Error.WriteLine("Full Auto setup paths are too long for the Windows build tools. Use a shorter installation location and extracted tools folder, then retry. Existing installs and saves are unchanged.");
            return 1;
        }
        catch (Exception error)
        {
            Console.Error.WriteLine(error.Message);
            return 1;
        }
    }

    private static void CheckSetupPathLengths(string output)
    {
        // Legacy directory maximum is 247 chars; backup gets a 42-char suffix.
        string backup = output + ".previous-" + new string('0', 32);
        string marker = Path.Combine(output + ".preparing", ReadyFile);
        if (backup.Length >= 248 || marker.Length >= 260)
            throw new PathTooLongException();
    }

    private static Dictionary<string, string> ReadOptions(string[] args)
    {
        var options = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (string arg in args)
        {
            if (arg == "--accept-vs-license" || arg == "--standalone-setup" || arg == "--play" || arg == "--check-ready")
            {
                options.Add(arg.Substring(2), "true");
                continue;
            }
            int separator = arg.IndexOf('=');
            if (!arg.StartsWith("--", StringComparison.Ordinal) || separator < 3)
                throw new ArgumentException("Expected --game=PATH --update=PATH --out=PATH.");
            string key = arg.Substring(2, separator - 2);
            if (key != "game" && key != "update" && key != "out")
                throw new ArgumentException("Unknown setup argument: " + key);
            options.Add(key, arg.Substring(separator + 1));
        }
        return options;
    }

    private static string Required(Dictionary<string, string> options, string key)
    {
        string value;
        if (!options.TryGetValue(key, out value) || string.IsNullOrWhiteSpace(value))
            throw new ArgumentException("Provide --" + key + "=PATH to set up Full Auto.");
        return value;
    }

    private static void Prepare(string output, Dictionary<string, string> options, string revision)
    {
        if (IsReady(output, revision))
        {
            // Play after a launcher update may omit both original copies.
            // An explicit replacement still needs to pass the same copy checks.
            string supplied;
            if (options.TryGetValue("update", out supplied))
                VerifyUpdate(ResolveInput(options, "update"));
            if (options.TryGetValue("game", out supplied))
                VerifyGame(ResolveInput(options, "game"));
            Progress("1", "Using the previously verified build; no new extraction was needed");
            return;
        }
        string previousRevision;
        bool replacing = FullAutoBuildRevision.ReadReady(output, SetupVersion, out previousRevision) && HasGameFiles(output) &&
                         File.Exists(Path.Combine(output, "bin", "full_auto.exe"));
        if (!replacing && (Directory.Exists(output) || File.Exists(output)))
            throw new IOException("Setup output already exists but isn't a verified Full Auto installation. Move that folder before running Easy Setup.");
        DateTime previousStamp = replacing ? File.GetLastWriteTimeUtc(Path.Combine(output, ReadyFile)) : DateTime.MinValue;
        // A prior run can verify and build successfully but be unable to
        // replace a running install. Its owned exact-revision output is
        // safe to commit on retry, without rehashing or recompiling it.
        string staging = output + ".preparing";
        string stagingOwner = Path.Combine(staging, ".full-auto-setup");
        bool staged = Directory.Exists(staging);
        if (staged && (!FullAutoBuildRevision.RealDirectory(staging) ||
                       !FullAutoBuildRevision.HasStageOwner(stagingOwner, SetupVersion, revision)))
            throw new IOException("Setup staging folder is occupied: " + staging);
        if (staged && IsReady(staging, revision))
        {
            string supplied;
            if (options.TryGetValue("update", out supplied)) VerifyUpdate(ResolveInput(options, "update"));
            if (options.TryGetValue("game", out supplied)) VerifyGame(ResolveInput(options, "game"));
            FinishInstallation(output, staging, revision, replacing, previousRevision, previousStamp);
            return;
        }
        if (replacing && (!options.ContainsKey("game") || !options.ContainsKey("update")))
            throw new IOException("This Full Auto installation is from an earlier build. Open Easy Setup and select your original game and Title Update 1 to rebuild.");

        string game = ResolveInput(options, "game");
        string update = ResolveInput(options, "update");
        VerifyUpdate(update);
        VerifyGame(game);

        string tools = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "tools");
        string rexglue = Path.Combine(tools, "sdk", "bin", "rexglue.exe");
        if (!File.Exists(rexglue))
            throw new FileNotFoundException("The package is missing the ReXGlue SDK build tool.");

        // Verify before creating a new stage. Never delete a partial or
        // another revision's stage silently.
        if (!staged)
        {
            if (Directory.Exists(staging) || File.Exists(staging))
                throw new IOException("Setup staging folder changed while checking the original game files.");
            Directory.CreateDirectory(staging);
            File.WriteAllText(stagingOwner, SetupVersion + "\n" + revision);
        }

        string gameRoot = Path.Combine(staging, "Game");
        string updateRoot = Path.Combine(staging, "TitleUpdate");
        Directory.CreateDirectory(gameRoot);
        Directory.CreateDirectory(updateRoot);
        string diagnostics = Path.Combine(staging, "build-diagnostics", "prepare");
        Directory.CreateDirectory(diagnostics);
        bool svod = !FullAutoSvod.IsIso(game);
        if (svod && (!FullAutoBuildRevision.RealDirectory(gameRoot) || Directory.GetFileSystemEntries(gameRoot).Length != 0))
            throw new IOException("An incomplete game extraction already occupies this setup stage. Move the partial stage aside and try again.");
        Progress("0.30", svod ? "Extracting the Full Auto SVOD package" : "Extracting the disc image");
        RunReXGlue(rexglue, "vfs dump " + Quote(game) + " " + Quote(gameRoot), diagnostics);
        if (svod)
        {
            Progress("0.40", "Verifying the extracted Full Auto game data");
            FullAutoSvod.VerifyExtracted(gameRoot, Path.Combine(tools, "svod-reference-tree.txt"));
        }
        Progress("0.45", "Extracting and staging Title Update 1");
        RunReXGlue(rexglue, "vfs dump " + Quote(update) + " " + Quote(updateRoot), diagnostics);
        File.Copy(Path.Combine(updateRoot, "default.xexp"), Path.Combine(gameRoot, "default.xexp"), true);
        string metadata = Path.Combine(staging, "Metadata");
        Directory.CreateDirectory(metadata);
        Progress("0.50", "Reading achievement metadata from your copy");
        RunReXGlue(rexglue, "init achievements " + Quote(Path.Combine(gameRoot, "default.xex")) +
                              " " + Quote(metadata), diagnostics);
        if (!HasGameFiles(staging))
            throw new IOException("Prepared game files are incomplete.");
        string powershell = Path.Combine(Environment.SystemDirectory, "WindowsPowerShell", "v1.0", "powershell.exe");
        string script = Path.Combine(tools, "build-full-auto.ps1");
        string command = "-NoLogo -NoProfile -File " + Quote(script) + " -BuildRoot " + Quote(staging);
        if (options.ContainsKey("accept-vs-license"))
            command += " -AcceptVsLicense";
        if (options.ContainsKey("standalone-setup"))
            command += " -PromptForBuildTools";
        int result = RunProcess(powershell, command, tools);
        if (result != 0 || !File.Exists(Path.Combine(staging, "bin", "full_auto.exe")))
            throw new IOException("The local build did not finish. Review the build-tools message above and rerun Easy Setup.");
        FullAutoBuildRevision.WriteReady(Path.Combine(staging, ReadyFile), SetupVersion, revision);
        FinishInstallation(output, staging, revision, replacing, previousRevision, previousStamp);
    }

    private static void FinishInstallation(string output, string staging, string revision,
                                           bool replacing, string previousRevision, DateTime previousStamp)
    {
        string observedRevision;
        if (replacing && (!FullAutoBuildRevision.ReadReady(output, SetupVersion, out observedRevision) ||
            directoryChanged(output, previousRevision, observedRevision, previousStamp)))
            throw new IOException("The previous Full Auto installation changed during setup. Neither installation was replaced.");
        string backup = FullAutoBuildRevision.Commit(staging, output, replacing, folder => IsReady(folder, revision));
        if (backup != null) Console.WriteLine("Previous installation kept at " + backup + ". Your settings and saves are unchanged.");
        Progress("1", "Full Auto and Title Update 1 are ready");
    }

    private static bool directoryChanged(string output, string expected, string observed, DateTime previousStamp)
    {
        return !string.Equals(expected, observed, StringComparison.Ordinal) ||
               File.GetLastWriteTimeUtc(Path.Combine(output, ReadyFile)) != previousStamp;
    }

    private static bool IsReady(string output, string expectedRevision)
    {
        return HasGameFiles(output) && FullAutoBuildRevision.HasCurrentExecutable(output, SetupVersion, expectedRevision);
    }

    private static int Play(string output, string data, string revision)
    {
        if (!IsReady(output, revision))
            throw new IOException("Run Easy Setup to verify your copies and build Full Auto locally before playing.");
        string bin = Path.Combine(output, "bin");
        if (!FullAutoLocalFolders.Ensure(data))
            Console.Error.WriteLine("Could not create one or more optional local Music or DLC/Mods folders. The game can still launch.");
        string profile = Path.Combine(data, "full_auto.toml");
        var paths = new[] {
            "--hid.drivers=sdl3,xinput",
            "--title.game_root=" + Path.Combine(output, "Game"),
            "--title.update_root=" + Path.Combine(output, "TitleUpdate"),
            "--title.metadata_root=" + Path.Combine(output, "Metadata"),
            "--app.config_file=" + profile,
            "--app.user_root=" + Path.Combine(data, "user"),
            "--app.cache_root=" + Path.Combine(data, "cache"),
            "--app.log_root=" + Path.Combine(data, "logs")
        };
        string fallback = ReadNativePromptFamily(Path.Combine(data, "cache", "last-input-family.txt"));
        string preference = ReadNativePromptPreference(profile);
        string family = preference == "auto" ? fallback : preference;
        string overlay = null;
        if (family == "switch" || family == "playstation" || family == "keyboard" || IsRetroPromptFamily(family) || IsSteamPromptFamily(family))
        {
            try { overlay = CreatePromptOverlay(Path.Combine(output, "Game"), family, profile); }
            catch (Exception ex) { Console.Error.WriteLine("Native prompts unavailable; using original Xbox art. " + ex.Message); }
        }
        try
        {
            var launch = new List<string>(paths);
            if (overlay != null) launch.Add("--title.game_vfs_overlay=" + overlay);
            return RunProcess(Path.Combine(bin, "full_auto.exe"), string.Join(" ", Array.ConvertAll(launch.ToArray(), Quote)), bin, false);
        }
        finally { DeletePromptOverlay(overlay); }
    }

    internal static string ReadNativePromptPreference(string profile)
    {
        try
        {
            var file = new FileInfo(profile);
            if (!file.Exists || file.Length > 128 * 1024) return "auto";
            var pair = new System.Text.RegularExpressions.Regex(
                @"^native_prompt_family\s*=\s*(?:""(?<value>[a-z]+)""|'(?<value>[a-z]+)')\s*(?:#.*)?$");
            var header = new System.Text.RegularExpressions.Regex(@"^\[full_auto\]\s*(?:#.*)?$");
            var keyHead = new System.Text.RegularExpressions.Regex(@"^native_prompt_family(?=[=\s]|$)");
            bool section = false;
            string choice = null;
            foreach (var raw in File.ReadLines(profile))
            {
                var line = raw.Trim();
                if (line.Length == 0 || line[0] == '#') continue;
                if (line.Contains(new string((char)34, 3)) || line.Contains(new string((char)39, 3))) return "auto";
                if (line[0] == '[')
                {
                    section = header.IsMatch(line);
                    continue;
                }
                if (!section || !keyHead.IsMatch(line)) continue;
                var match = pair.Match(line);
                if (!match.Success || choice != null) return "auto";
                choice = match.Groups["value"].Value;
            }
            return choice == "xbox" || choice == "keyboard" || choice == "playstation" || choice == "switch" || IsRetroPromptFamily(choice) || IsSteamPromptFamily(choice)
                ? choice : "auto";
        }
        catch (IOException) { return "auto"; }
        catch (UnauthorizedAccessException) { return "auto"; }
    }

    private static bool IsRetroPromptFamily(string family)
    {
        return family == "wii" || family == "wiinunchuk" || family == "gamecube";
    }

    private static bool IsSteamPromptFamily(string family)
    {
        return family=="steamcontroller" || family=="steamlegacy";
    }

    // Return physical labels for the logical host route. Missing buttons
    // are not relabelled as unrelated controls.
    internal static string[] RetroPromptLabels(string family)
    {
        if (IsSteamPromptFamily(family))
            return new[] { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "L3",
                           family=="steamlegacy" ? "Right Trackpad" : "R3", "Menu", "View" };
        if (family == "gamecube")
            return new[] { "A", "B", "X", "Y", "-", "Z", "L", "R", "-", "-", "Start", "-" };
        if (family == "wiinunchuk")
            return new[] { "A", "B", "1", "2", "C", "-", "Z", "-", "-", "-", "+", "-" };
        if (family == "wii")
            return new[] { "A", "B", "1", "2", "-", "-", "-", "-", "-", "-", "+", "-" };
        return null;
    }

    private static string ReadNativePromptFamily(string cacheFile)
    {
        try
        {
            using (var input = File.OpenRead(cacheFile))
            {
                if (input.Length < 1 || input.Length > 16) return "xbox";
                using (var reader = new StreamReader(input))
                {
                    string family = reader.ReadToEnd().Trim();
                    return family == "keyboard" || family == "playstation" || family == "switch" || IsRetroPromptFamily(family) || IsSteamPromptFamily(family)
                        ? family : "xbox";
                }
            }
        }
        catch (IOException) { return "xbox"; }
        catch (UnauthorizedAccessException) { return "xbox"; }
    }

    // The game loads each native prompt archive into memory at startup.
    private static string CreatePromptOverlay(string gameRoot, string family, string profile)
    {
        string root = Path.Combine(Path.GetTempPath(), "FullAuto-prompts-" + Guid.NewGuid().ToString("N"));
        try
        {
            string media = Path.Combine(root, "Media");
            Directory.CreateDirectory(media);
            var bindings = family == "keyboard" ? ReadPromptBindings(profile) : null;
            foreach (string name in new[] { "ui.xzp", "uigame.xzp" })
                WritePromptArchiveWithBindings(Path.Combine(gameRoot, "Media", name), Path.Combine(media, name),
                                               family, bindings);
            return root;
        }
        catch
        {
            DeletePromptOverlay(root);
            throw;
        }
    }

    private static void DeletePromptOverlay(string root)
    {
        if (root == null) return;
        try
        {
            string media = Path.Combine(root, "Media");
            File.Delete(Path.Combine(media, "ui.xzp"));
            File.Delete(Path.Combine(media, "uigame.xzp"));
            if (Directory.Exists(media)) Directory.Delete(media);
            if (Directory.Exists(root)) Directory.Delete(root);
        }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
    }

    private static int ReadBE32(byte[] bytes, int offset)
    {
        return (bytes[offset] << 24) | (bytes[offset + 1] << 16) |
               (bytes[offset + 2] << 8) | bytes[offset + 3];
    }

    // Read only the simple HID strings emitted by both launcher and standalone settings.
    // Never write the input profile or interpret other TOML sections as key bindings.
    private static Dictionary<string, string> ReadPromptBindings(string profile)
    {
        var values = new Dictionary<string, string>(StringComparer.Ordinal);
        if (!File.Exists(profile)) return values;
        try
        {
            if (new FileInfo(profile).Length > 128 * 1024) return values;
            var table = new System.Text.RegularExpressions.Regex(@"^\s*\[(?<key>[A-Za-z0-9_.-]+)\]\s*(?:#.*)?$");
            var pair = new System.Text.RegularExpressions.Regex(
                @"^\s*(?<key>keybind_[a-z0-9_]+)\s*=\s*(?:""(?<value>[^""\\]*)""|'(?<value>[^']*)')\s*(?:#.*)?$");
            bool inHid = false;
            var seen = new HashSet<string>(StringComparer.Ordinal);
            foreach (string line in File.ReadLines(profile))
            {
                if (line.Contains("\"\"\"") || line.Contains(new string((char)39, 3))) return new Dictionary<string, string>();
                if (line.TrimStart().StartsWith("[", StringComparison.Ordinal))
                {
                    var name = table.Match(line);
                    inHid = name.Success && name.Groups["key"].Value == "hid";
                    continue;
                }
                if (!inHid) continue;
                var binding = pair.Match(line);
                if (!binding.Success) continue;
                string key = binding.Groups["key"].Value.Substring(8);
                if (!seen.Add(key)) return new Dictionary<string, string>();
                values.Add(key, binding.Groups["value"].Value);
            }
        }
        catch (IOException) { return new Dictionary<string, string>(); }
        catch (UnauthorizedAccessException) { return new Dictionary<string, string>(); }
        return values;
    }

    // Vocabulary from the pinned ReXGlue 0.14 virtual_key.cpp and input_source.cpp.
    // Invalid rows keep the original caption: the runtime also rejects the whole row.
    private static readonly HashSet<string> PromptVirtualKeys = new HashSet<string>(
        ("F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12 F13 F14 F15 F16 F17 F18 F19 F20 F21 F22 F23 F24 A B C D E F G H I J K L M N O P Q R S T U V W X Y Z 0 1 2 3 4 5 6 7 8 9 Backtick Minus Plus Comma Period Semicolon Slash Backslash LBracket RBracket Quote Escape Return Space Tab Backspace Delete Insert Home End PageUp PageDown Left Right Up Down Shift Control Alt Numpad0 Numpad1 Numpad2 Numpad3 Numpad4 Numpad5 Numpad6 Numpad7 Numpad8 Numpad9 NumpadEnter NumpadPlus NumpadMinus NumpadStar NumpadSlash PrintScreen Pause CapsLock NumLock ScrollLock LMB RMB MMB Mouse4 Mouse5 WheelUp WheelDown").Split(' '), StringComparer.Ordinal);
    private static readonly HashSet<string> PromptPadKeys = new HashSet<string>(
        ("PadDUp PadDDown PadDLeft PadDRight PadStart PadBack PadLS PadRS PadA PadB PadX PadY PadLT PadRT PadLB PadRB LStickUp LStickDown LStickRight LStickLeft RStickUp RStickDown RStickRight RStickLeft LStick RStick").Split(' '), StringComparer.Ordinal);

    private static string KeyboardBadge(Dictionary<string, string> bindings, string key,
                                        string fallback, bool preferMouse = false)
    {
        string value;
        if (bindings == null || !bindings.TryGetValue(key, out value)) return fallback;
        string keyboard = null, pointer = null;
        foreach (string item in value.Split(','))
        {
            string token = item.Trim();
            if (token.Length == 0 || PromptPadKeys.Contains(token)) continue;
            string[] parts = token.Split('+');
            int modifiers = 0;
            for (int index = 0; index + 1 < parts.Length; ++index)
            {
                switch (parts[index])
                {
                    case "Shift": modifiers |= 1; break;
                    case "Ctrl":
                    case "Control": modifiers |= 2; break;
                    case "Alt": modifiers |= 4; break;
                    default: return fallback;
                }
            }

            string label = parts[parts.Length - 1];
            if (label == "Ctrl") label = "Control";
            if (!PromptVirtualKeys.Contains(label)) return fallback;
            if ((label == "Shift" && (modifiers & 1) != 0) ||
                (label == "Control" && (modifiers & 2) != 0) ||
                (label == "Alt" && (modifiers & 4) != 0)) return fallback;
            bool mouse = label == "LMB" || label == "RMB" || label == "MMB" ||
                         label == "Mouse4" || label == "Mouse5" ||
                         label == "WheelUp" || label == "WheelDown";
            switch (label)
            {
                case "Return":
                case "NumpadEnter": label = "Enter"; break;
                case "Escape": label = "Esc"; break;
                case "Backspace": label = "Bksp"; break;
                case "PageUp": label = "PgUp"; break;
                case "PageDown": label = "PgDn"; break;
                case "Control": label = "Ctrl"; break;
            }
            label = ((modifiers & 1) != 0 ? "Shift+" : "") +
                    ((modifiers & 2) != 0 ? "Ctrl+" : "") +
                    ((modifiers & 4) != 0 ? "Alt+" : "") + label;
            if (mouse && pointer == null) pointer = label;
            if (!mouse && keyboard == null) keyboard = label;
        }
        return (preferMouse ? pointer ?? keyboard : keyboard ?? pointer) ?? "None";
    }
    private static void WritePromptArchive(string original, string modified, string family)
    {
        WritePromptArchiveWithBindings(original, modified, family, null);
    }

    private static void WritePromptArchiveWithBindings(string original, string modified, string family,
                                                        Dictionary<string, string> bindings)
    {
        var info = new FileInfo(original);
        if (!info.Exists || info.Length < 30 || info.Length > 32 * 1024 * 1024)
            throw new IOException("Full Auto prompt archive is missing or unsupported.");
        byte[] data = File.ReadAllBytes(original);
        if (ReadBE32(data, 0) != 0x5855495a || ReadBE32(data, 4) != 1 ||
            ReadBE32(data, 8) != data.Length)
            throw new IOException("Full Auto prompt archive has an unknown header.");
        int start = checked(ReadBE32(data, 16) + 22);
        int count = (data[20] << 8) | data[21], cursor = 22, changed = 0;
        if (start < 30 || start >= data.Length - 8 || count < 1 || count > 4096)
            throw new IOException("Full Auto prompt index is malformed.");

        var art = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        string[] source = { "a", "b", "x", "y", "lb", "rb", "lt", "rt", "ls", "rs", "start", "back" };
        string[] ps = { "cross", "circle", "square", "triangle", "L1", "R1", "L2", "R2", "L3", "R3", "Menu", "Share" };
        string[] sw = { "B", "A", "Y", "X", "L", "R", "ZL", "ZR", "L3", "R3", "+", "-" };
        string[] kb = {
            KeyboardBadge(bindings, "a", "Enter"), KeyboardBadge(bindings, "b", "Esc"),
            KeyboardBadge(bindings, "x", "Space"), KeyboardBadge(bindings, "y", "V"),
            KeyboardBadge(bindings, "left_shoulder", "Q"), KeyboardBadge(bindings, "right_shoulder", "E"),
            KeyboardBadge(bindings, "left_trigger", "S"), KeyboardBadge(bindings, "right_trigger", "W"),
            KeyboardBadge(bindings, "lstick_left", "A") + "/" + KeyboardBadge(bindings, "lstick_right", "D"),
            "Mouse", KeyboardBadge(bindings, "start", "P"), KeyboardBadge(bindings, "back", "Tab")
        };
        string[] labels = family == "playstation" ? ps : family == "switch" ? sw : RetroPromptLabels(family) ?? kb;
        for (int i = 0; i < source.Length; ++i) art.Add(source[i], labels[i]);
        art.Add("a_bw", labels[0]);
        art.Add("b_bw", labels[1]);
        art.Add("x_bw", labels[2]);
        art.Add("y_bw", labels[3]);
        art.Add("a-small", labels[0]);
        art.Add("pause", labels[10]);
        art.Add("pad", family == "keyboard" ? "Arrows" : "D-Pad");
        art.Add("pad_demo", art["pad"]);
        art.Add("lts", family == "keyboard" ? kb[8] : family == "wii" ? "D-Pad" : "L Stick");
        art.Add("rts", family == "keyboard" ? kb[9] : family == "gamecube" ? "C Stick" : IsRetroPromptFamily(family) ? "-" : family=="steamlegacy" ? "Right Trackpad" : "R Stick");
        art.Add("rts_noletters", art["rts"]);

        for (int i = 0; i < count; ++i)
        {
            // The byte count and payload offset precede each length-prefixed name.
            if (cursor > start - 9) throw new IOException("Full Auto prompt index is truncated.");
            int size = ReadBE32(data, cursor), relative = ReadBE32(data, cursor + 4);
            cursor += 8;
            int chars = data[cursor++];
            int end = cursor + 2 * chars;
            if (chars == 0 || end > start) throw new IOException("Full Auto prompt name is truncated.");
            if (size < 0 || relative < 0 || (long)start + relative + size > data.Length)
                throw new IOException("Full Auto archive payload is outside the file.");
            string name = System.Text.Encoding.BigEndianUnicode.GetString(data, cursor, 2 * chars);
            cursor = end;
            const string prefix = "Media\\";
            if (!name.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)) continue;
            string file = name.Substring(prefix.Length);
            if (file.StartsWith("InGame\\", StringComparison.OrdinalIgnoreCase)) file = file.Substring(7);
            if (!file.EndsWith(".dds", StringComparison.OrdinalIgnoreCase)) continue;
            string glyph = file.Substring(0, file.Length - 4);
            bool directHudButton = name.StartsWith("Media\\InGame\\", StringComparison.OrdinalIgnoreCase) &&
                (glyph.Equals("A", StringComparison.OrdinalIgnoreCase) ||
                 glyph.Equals("B", StringComparison.OrdinalIgnoreCase) ||
                 glyph.Equals("X", StringComparison.OrdinalIgnoreCase) ||
                 glyph.Equals("Y", StringComparison.OrdinalIgnoreCase));
            if (glyph.StartsWith("button_", StringComparison.OrdinalIgnoreCase))
                glyph = glyph.Substring(7);
            else if (!directHudButton &&
                     !name.Equals("Media\\A-small.dds", StringComparison.OrdinalIgnoreCase))
                continue; // Only the audited aliases use this supported DDS format.
            string label;
            if (!art.TryGetValue(glyph, out label)) continue;
            if (size < 128)
                throw new IOException("Full Auto DDS prompt is truncated.");
            int offset = start + relative;
            int h = BitConverter.ToInt32(data, offset + 12), w = BitConverter.ToInt32(data, offset + 16);
            // Require exactly the DDS format and tightly packed BGRA layout audited in the supported title.
            if (ReadBE32(data, offset) != 0x44445320 || BitConverter.ToInt32(data, offset + 4) != 124 ||
                w <= 0 || w > 256 || h <= 0 || h > 128 || size != 128 + 4 * w * h ||
                BitConverter.ToInt32(data, offset + 76) != 32 || BitConverter.ToInt32(data, offset + 80) != 65 ||
                BitConverter.ToInt32(data, offset + 88) != 32 ||
                BitConverter.ToUInt32(data, offset + 92) != 0x00ff0000 ||
                BitConverter.ToUInt32(data, offset + 96) != 0x0000ff00 ||
                BitConverter.ToUInt32(data, offset + 100) != 0x000000ff ||
                BitConverter.ToUInt32(data, offset + 104) != 0xff000000)
                throw new IOException("Full Auto DDS prompt has an unknown pixel format.");
            var key = glyph.ToLowerInvariant().Replace("_bw", "");
            // Direct HUD art can use mouse shortcuts; pause/menu badges show Enter and Esc.
            if (family == "keyboard" && directHudButton && key == "a")
                label = KeyboardBadge(bindings, "a", "LMB", true);
            if (family == "keyboard" && directHudButton && key == "b")
                label = KeyboardBadge(bindings, "b", "RMB", true);
            // A wide badge has its button in the first 50 columns. Preserve
            // the original label background, tail and their pixel positions.
            if (w == 234 && h == 50)
            {
                var icon = new byte[4 * h * h];
                DrawNativePrompt(icon, 0, h, h, label, family);
                for (int y = 0; y < h; ++y)
                    Buffer.BlockCopy(icon, 4 * y * h, data, offset + 128 + 4 * y * w, 4 * h);
            }
            else
            {
                DrawNativePrompt(data, offset + 128, w, h, label, family);
            }
            ++changed;
        }
        if (cursor != start || changed < 6)
            throw new IOException("Full Auto prompt archive did not match the supported layout.");
        using (var stream = new FileStream(modified, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            stream.Write(data, 0, data.Length);
    }

    private static string LicensedPromptArt(string family, string label)
    {
        string name = null;
        if (IsSteamPromptFamily(family))
        {
            string glyph = null;
            switch(label) {
                case "A": case "B": case "X": case "Y": glyph="button_"+label.ToLowerInvariant(); break;
                case "LB": glyph="left_bumper"; break;
                case "RB": glyph="right_bumper"; break;
                case "LT": glyph="left_trigger"; break;
                case "RT": glyph="right_trigger"; break;
                case "Menu": glyph="menu"; break;
                case "View": glyph="view"; break;
                case "D-Pad": glyph="dpad"; break;
                case "Right Trackpad": glyph="original_right_pad"; break;
            }
            if(glyph!=null) name="steam_controller_"+glyph;
        }
        else if (family == "playstation")
        {
            if (label == "cross" || label == "circle" || label == "square" || label == "triangle")
                name = "playstation_button_color_" + label;
            else if (label == "L1" || label == "L2" || label == "R1" || label == "R2")
                name = "playstation_trigger_" + label.ToLowerInvariant();
            else if (label == "L3") name = "playstation_button_l3";
            else if (label == "Menu") name = "playstation4_button_options";
        }
        else if (family == "switch")
        {
            if (label == "+") name = "switch_button_plus";
            else if (label == "L3") name = "switch_stick_l_press";
            else if (label == "A" || label == "B" || label == "X" || label == "Y" ||
                     label == "L" || label == "R" || label == "ZL" || label == "ZR")
                name = "switch_button_" + label.ToLowerInvariant();
        }
        else if (family == "keyboard")
        {
            if (label == "Enter") name = "keyboard_enter";
            else if (label == "Esc") name = "keyboard_escape";
            else if (label == "Space") name = "keyboard_space_icon";
            else if (label == "Tab") name = "keyboard_tab_icon";
            else if (label == "LMB") name = "mouse_left";
        }
        return name == null ? null : Path.Combine(AppDomain.CurrentDomain.BaseDirectory,
            "tools", "prompt-art", name + ".png");
    }

    private static void DrawNativePrompt(byte[] buffer, int offset, int w, int h, string label, string family)
    {
        // Kenney CC0 prompt art also used by UNO. Unmatched labels are drawn locally.
        string artwork = LicensedPromptArt(family, label);
        using (var badge = artwork != null && File.Exists(artwork) ? new System.Drawing.Bitmap(artwork) : null)
        using (var image = new System.Drawing.Bitmap(w, h, System.Drawing.Imaging.PixelFormat.Format32bppArgb))
        using (var g = System.Drawing.Graphics.FromImage(image))
        using (var fill = new System.Drawing.SolidBrush(System.Drawing.Color.FromArgb(235, 32, 32, 44)))
        using (var pen = new System.Drawing.Pen(System.Drawing.Color.White, Math.Max(2, h / 16.0f)))
        using (var text = new System.Drawing.Font(System.Drawing.FontFamily.GenericSansSerif,
                                                  h * Math.Min(label.Length > 3 ? 0.28f : 0.39f, 1.7f / Math.Max(1, label.Length)),
                                                  System.Drawing.FontStyle.Bold, System.Drawing.GraphicsUnit.Pixel))
        using (var center = new System.Drawing.StringFormat())
        {
            g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
            g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;
            float side = h * 0.78f, x = (w - side) / 2f, y = (h - side) / 2f;
            float midX = w / 2f, midY = h / 2f, rad = h * 0.2f;
            if (badge != null)
            {
                g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                float fit = Math.Min(side / badge.Width, side / badge.Height);
                float iw = badge.Width * fit, ih = badge.Height * fit;
                g.DrawImage(badge, midX - iw / 2, midY - ih / 2, iw, ih);
            }
            else
            {
                if (family == "keyboard")
                {
                    float cap = Math.Min(w - 4, side * (label.Length > 2 ? 1.4f : 1.0f));
                    g.FillRectangle(fill, midX-cap/2, y, cap, side);
                    g.DrawRectangle(pen, midX-cap/2, y, cap, side);
                }
                else
                {
                    g.FillEllipse(fill, x, y, side, side);
                    g.DrawEllipse(pen, x, y, side, side);
                }
            if (label == "cross")
            {
                g.DrawLine(pen, midX-rad, midY-rad, midX+rad, midY+rad);
                g.DrawLine(pen, midX-rad, midY+rad, midX+rad, midY-rad);
            }
            else if (label == "circle")
                g.DrawEllipse(pen, midX-rad, midY-rad, 2*rad, 2*rad);
            else if (label == "square")
                g.DrawRectangle(pen, midX-rad, midY-rad, 2*rad, 2*rad);
            else if (label == "triangle")
                g.DrawPolygon(pen, new[] { new System.Drawing.PointF(midX,midY-rad),
                                           new System.Drawing.PointF(midX-rad,midY+rad),
                                           new System.Drawing.PointF(midX+rad,midY+rad) });
            else
            {
                center.Alignment = center.LineAlignment = System.Drawing.StringAlignment.Center;
                center.FormatFlags = System.Drawing.StringFormatFlags.NoWrap;
                g.DrawString(label, text, System.Drawing.Brushes.White,
                             new System.Drawing.RectangleF(2,y,w-4,side), center);
            }
            }
            var pixels = image.LockBits(new System.Drawing.Rectangle(0,0,w,h),
                System.Drawing.Imaging.ImageLockMode.ReadOnly, System.Drawing.Imaging.PixelFormat.Format32bppArgb);
            try
            {
                for (int row = 0; row < h; ++row)
                    System.Runtime.InteropServices.Marshal.Copy(IntPtr.Add(pixels.Scan0, pixels.Stride * row),
                                                               buffer, offset + 4*w*row, 4*w);
            }
            finally { image.UnlockBits(pixels); }
        }
    }
    private static bool HasGameFiles(string output)
    {
        return File.Exists(Path.Combine(output, "Game", "default.xex")) &&
               File.Exists(Path.Combine(output, "Game", "default.xexp")) &&
               File.Exists(Path.Combine(output, "TitleUpdate", "default.xexp")) &&
               File.Exists(Path.Combine(output, "Metadata", "achievements.toml"));
    }

    // Easy Setup accepts both original files together. Report a rejected input to the
    // launcher using its documented protocol, keeping the other valid pick intact.
    // The same verification still runs in standalone/manual setup.
    private static string ResolveInput(Dictionary<string, string> options, string id)
    {
        try { return Path.GetFullPath(Required(options, id)); }
        catch (ArgumentException)
        {
            SayWrongInput(id, "Choose the original " + (id == "game" ? "Full Auto ISO or SVOD header." : "Full Auto Title Update 1 package."));
            throw;
        }
        catch (NotSupportedException)
        {
            SayWrongInput(id, "Choose an accessible local file.");
            throw;
        }
        catch (IOException)
        {
            SayWrongInput(id, "The selected file path is unavailable. Choose it again.");
            throw;
        }
    }

    private static void SayWrongInput(string id, string reason)
    {
        Console.WriteLine("wrong-input " + id + " " + reason.Replace('\r', ' ').Replace('\n', ' '));
    }

    private static void VerifySelectedInput(string id, Action verify)
    {
        try { verify(); }
        catch (FileNotFoundException) { SayWrongInput(id, "The selected file isn't there anymore. Choose it again."); throw; }
        catch (DirectoryNotFoundException) { SayWrongInput(id, "The selected folder isn't there anymore. Reconnect the drive or choose the file again."); throw; }
        catch (UnauthorizedAccessException) { SayWrongInput(id, "The selected file couldn't be opened. Choose an accessible local copy."); throw; }
        catch (IOException error) { SayWrongInput(id, error.Message); throw; }
    }

    private static void VerifyUpdate(string path)
    {
        VerifySelectedInput("update", delegate {
        Progress("0.05", "Verifying Title Update 1");
        Verify(path, 774144, "FFE075C86DDC5C9CC782A7EEE7E6E55534B533A15CCF5DEF72D354FB7A2CC8F3", "Title Update 1");
        });
    }

    private static void VerifyGame(string path)
    {
        VerifySelectedInput("game", delegate {
        if (FullAutoSvod.IsIso(path))
        {
            Progress("0.15", "Verifying the Full Auto disc image");
            Verify(path, 7834892288L, "B20B60204C2CC3CDDCE92244F240D600D815ABA817F6DC4257E988D059E53064", "Full Auto ISO");
        }
        else
        {
            Progress("0.15", "Checking the Full Auto SVOD header and companion data");
            FullAutoSvod.VerifyHeader(path);
        }
        });
    }

    private static void Verify(string path, long size, string hash, string name)
    {
        using (FileStream file = File.Open(path, FileMode.Open, FileAccess.Read, FileShare.Read))
        using (SHA256 sha256 = SHA256.Create())
        {
            if (file.Length != size || BitConverter.ToString(sha256.ComputeHash(file)).Replace("-", "") != hash)
                throw new IOException(name + " does not match the supported USA/Europe ISO and TU1 pair.");
        }
    }

    private static string Quote(string value)
    {
        // These are canonical file and directory paths without a trailing separator.
        return "\"" + value + "\"";
    }

    private static void RunReXGlue(string executable, string arguments, string logDirectory)
    {
        int result = RunProcess(executable, arguments, Path.GetDirectoryName(executable), true, logDirectory);
        if (result != 0)
            throw new IOException("ReXGlue extraction failed with exit code " + result + ".");
    }

    private static int RunProcess(string executable, string arguments, string workingDirectory, bool forwardOutput = true, string logDirectory = null)
    {
        using (var process = new Process())
        {
            process.StartInfo = new ProcessStartInfo(executable, arguments) {
            UseShellExecute = false,
            CreateNoWindow = true,
            WorkingDirectory = workingDirectory,
            RedirectStandardOutput = forwardOutput,
            RedirectStandardError = forwardOutput
            };
            if (logDirectory != null) process.StartInfo.EnvironmentVariables["REX_APP_LOG_ROOT"] = logDirectory;
            if (forwardOutput)
            {
                process.OutputDataReceived += (_, line) => { if (line.Data != null) Console.Out.WriteLine(line.Data); };
                process.ErrorDataReceived += (_, line) => { if (line.Data != null) Console.Error.WriteLine(line.Data); };
            }
            process.Start();
            if (forwardOutput)
            {
                process.BeginOutputReadLine();
                process.BeginErrorReadLine();
            }
            process.WaitForExit();
            return process.ExitCode;
        }
    }

    private static void Progress(string fraction, string message)
    {
        Console.WriteLine("progress " + fraction + " " + message);
        Console.Out.Flush();
    }
}


