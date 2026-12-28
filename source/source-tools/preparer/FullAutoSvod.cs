using System;
using System.Collections.Generic;
using System.IO;
using System.Security.Cryptography;

internal static class FullAutoSvod
{
    internal static bool IsIso(string path)
    {
        return string.Equals(Path.GetExtension(path), ".iso", StringComparison.OrdinalIgnoreCase);
    }

    internal static void VerifyHeader(string path)
    {
        var ext = Path.GetExtension(path);
        if (ext.Length != 0 && !ext.Equals(".svod", StringComparison.OrdinalIgnoreCase))
            throw new IOException("Choose a supported Full Auto ISO or the SVOD/Games on Demand header file.");
        if ((File.GetAttributes(path) & (FileAttributes.Directory | FileAttributes.ReparsePoint)) != 0)
            throw new IOException("Choose a local SVOD header file, not a folder or link.");
        // Public ReXGlue XContent metadata layout. This is format identification,
        // not signature verification. The actual source is opened by ReXGlue.
        uint fragments;
        using (var f = File.Open(path, FileMode.Open, FileAccess.Read, FileShare.Read))
        using (var read = new BinaryReader(f))
        {
            if (f.Length < 0x971a || f.Length > 64 * 1024 * 1024)
                throw new IOException("This is not a supported SVOD header.");
            uint magic = BE(read);
            if (magic != 0x4c495645 && magic != 0x50495253 && magic != 0x434f4e20)
                throw new IOException("This is not a recognized Xbox 360 content header.");
            f.Position = 0x360;
            if (BE(read) != 0x534507d5) throw new IOException("This header does not identify Full Auto.");
            f.Position = 0x39d;
            fragments = BE(read);
            f.Position = 0x3a9;
            if (BE(read) != 1 || fragments < 2 || fragments > 256)
                throw new IOException("Expected a complete, multi-file Full Auto SVOD package.");
        }
        var data = path + ".data";
        if (!Directory.Exists(data) || (File.GetAttributes(data) & FileAttributes.ReparsePoint) != 0)
            throw new IOException("Keep the SVOD header next to its matching .data folder.");
        long bytes = 0;
        var count = 0;
        var ordinals = new HashSet<int>();
        foreach (string entry in Directory.EnumerateFileSystemEntries(data))
        {
            if (++count > fragments || (File.GetAttributes(entry) & (FileAttributes.Directory | FileAttributes.ReparsePoint)) != 0)
                throw new IOException("The SVOD data folder has unexpected entries.");
            var name = Path.GetFileName(entry);
            int n;
            if (name.Length != 8 || !name.StartsWith("Data", StringComparison.OrdinalIgnoreCase) ||
                !int.TryParse(name.Substring(4), out n) || n < 0 || n >= fragments ||
                !name.Substring(4).Equals(n.ToString("D4"), StringComparison.Ordinal) || !ordinals.Add(n))
                throw new IOException("The SVOD data folder does not contain the original numbered fragments.");
            var length = new FileInfo(entry).Length;
            if (length <= 0 || length > 512L * 1024 * 1024) throw new IOException("Invalid SVOD fragment size.");
            bytes += length;
        }
        if (count != fragments || bytes > 16L * 1024 * 1024 * 1024)
            throw new IOException("The SVOD data folder is incomplete or exceeds the supported disc size.");
    }

    private static uint BE(BinaryReader r)
    {
        return ((uint)r.ReadByte() << 24) | ((uint)r.ReadByte() << 16)
             | ((uint)r.ReadByte() << 8) | r.ReadByte();
    }

    internal static void VerifyExtracted(string root, string reference, bool installedReference = false)
    {
        var entries = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (var line in File.ReadLines(reference))
        {
            var row = line.Split('\t');
            if (row.Length != 3 || row[0].Length != 64
                || Path.IsPathRooted(row[2]) || row[2].Contains("\\") || row[2].Contains(":") ||
                row[2].Split('/').AnyBadComponent())
                throw new IOException("Invalid Full Auto content-verification manifest.");
            entries.Add(row[2], row[0] + "\t" + row[1]);
        }
        if (!entries.ContainsKey("default.xex")) throw new IOException("Missing reference game executable.");
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        VerifyFolder(root, "", entries, seen, installedReference);
        if (seen.Count != entries.Count) throw new IOException("This SVOD copy is missing the verified Full Auto game files.");
    }

    private static bool AnyBadComponent(this string[] parts)
    {
        foreach (var p in parts)
            if (p.Length == 0 || p == "." || p == "..") return true;
        return false;
    }

    private static void VerifyFolder(string dir, string prefix, Dictionary<string, string> entries,
                                     HashSet<string> seen, bool installedReference)
    {
        if ((File.GetAttributes(dir) & FileAttributes.ReparsePoint) != 0)
            throw new IOException("The extracted game may not contain redirected folders.");
        foreach (string entry in Directory.EnumerateFileSystemEntries(dir))
        {
            var attr = File.GetAttributes(entry);
            var name = Path.GetFileName(entry);
            var relative = prefix + name;
            if ((attr & FileAttributes.ReparsePoint) != 0)
                throw new IOException("The extracted game may not contain redirected files.");
            if (relative.Equals("$SystemUpdate", StringComparison.OrdinalIgnoreCase)) continue;
            if (installedReference && relative.Equals("default.xexp", StringComparison.OrdinalIgnoreCase)) continue;
            if ((attr & FileAttributes.Directory) != 0)
            {
                VerifyFolder(entry, relative + "/", entries, seen, installedReference);
                continue;
            }
            string expected;
            if (!entries.TryGetValue(relative, out expected) || !seen.Add(relative))
                throw new IOException("This SVOD has game files outside the supported Full Auto revision.");
            using (var f = File.Open(entry, FileMode.Open, FileAccess.Read, FileShare.Read))
            using (var sha = SHA256.Create())
            {
                var parts = expected.Split('\t');
                long size;
                if (!long.TryParse(parts[1], out size) || f.Length != size ||
                    BitConverter.ToString(sha.ComputeHash(f)).Replace("-", "") != parts[0])
                    throw new IOException("This SVOD game data does not match the verified Full Auto revision: " + relative);
            }
        }
    }
}
