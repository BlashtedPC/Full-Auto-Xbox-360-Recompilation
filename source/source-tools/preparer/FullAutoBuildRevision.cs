using System;
using System.IO;
using System.Text;
using System.Security.Cryptography;

internal static class FullAutoBuildRevision
{
    internal const string RevisionFile = "build-revision.txt";
    internal const string ReadyFile = "install-ready.txt";

    internal static string ReadRelease(string programDirectory)
    {
        string file = Path.Combine(programDirectory, "tools", RevisionFile);
        string value = ReadSmallText(file);
        if (value == null || !Valid(value.TrimEnd('\r', '\n')))
            throw new IOException("Full Auto setup is missing its build revision. Re-extract the complete Windows ZIP.");
        return value.TrimEnd('\r', '\n');
    }

    internal static bool Valid(string value)
    {
        if (value == null || value.Length != 64) return false;
        foreach (char ch in value)
            if ((ch < '0' || ch > '9') && (ch < 'a' || ch > 'f')) return false;
        return true;
    }

    private static string ReadSmallText(string path)
    {
        try
        {
            var fi = new FileInfo(path);
            if (!fi.Exists || fi.Length > 256 ||
                (fi.Attributes & FileAttributes.ReparsePoint) != 0) return null;
            using (var input = fi.Open(FileMode.Open, FileAccess.Read, FileShare.Read))
            {
                var bytes = new byte[257];
                int total = 0, n;
                while (total < bytes.Length && (n = input.Read(bytes, total, bytes.Length - total)) > 0) total += n;
                if (total == bytes.Length) return null;
                return new UTF8Encoding(false, true).GetString(bytes, 0, total);
            }
        }
        catch (IOException) { return null; }
        catch (UnauthorizedAccessException) { return null; }
        catch (DecoderFallbackException) { return null; }
    }

    internal static bool HasStageOwner(string path, string protocol, string revision)
    {
        return Valid(revision) && string.Equals(ReadSmallText(path),protocol+"\n"+revision,StringComparison.Ordinal);
    }

    internal static bool ReadReady(string output, string protocol, out string revision)
    {
        revision = null;
        if (!RealDirectory(output)) return false;
        string raw = ReadSmallText(Path.Combine(output, ReadyFile));
        if (raw == null) return false;
        raw = raw.TrimEnd('\r', '\n').Replace("\r\n", "\n");
        string[] parts = raw.Split('\n');
        if (parts.Length == 0 || !string.Equals(parts[0], protocol, StringComparison.Ordinal)) return false;
        if (parts.Length == 1) return true;  // known legacy install: it may be preserved, never marked current
        const string prefix = "build-revision=";
        if ((parts.Length != 2 && parts.Length != 3) || !parts[1].StartsWith(prefix, StringComparison.Ordinal)) return false;
        if (parts.Length == 3 && !(parts[2].StartsWith("exe-sha256=", StringComparison.Ordinal) &&
            Valid(parts[2].Substring("exe-sha256=".Length)))) return false;
        string code = parts[1].Substring(prefix.Length);
        if (!Valid(code)) return false;
        revision = code;
        return true;
    }

    private static string MeasureNativeExecutable(string output)
    {
        string bin = Path.Combine(output,"bin");
        if(!RealDirectory(bin))return null;
        string path = Path.Combine(bin,"full_auto.exe");
        var info = new FileInfo(path);
        if(!info.Exists||info.Length<4096||info.Length>192L*1024*1024||
           (info.Attributes & (FileAttributes.ReparsePoint|FileAttributes.Offline|FileAttributes.Directory))!=0)
            return null;
        try{
            using (var file = new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read))
            using (var reader = new BinaryReader(file))
            {
                if(file.Length<4096||file.Length>192L*1024*1024||reader.ReadUInt16()!=0x5a4d)return null;
                file.Position=0x3c;
                int pe=reader.ReadInt32();
                if(pe<0x40||pe>file.Length-26)return null;
                file.Position=pe;
                if(reader.ReadUInt32()!=0x4550||reader.ReadUInt16()!=0x8664)return null;
                file.Position=pe+24;
                if(reader.ReadUInt16()!=0x20b)return null;
                file.Position=0;
                using(var sha=SHA256.Create())
                    return BitConverter.ToString(sha.ComputeHash(file)).Replace("-","").ToLowerInvariant();
            }
        } catch(IOException){return null;} catch(UnauthorizedAccessException){return null;}
    }

    internal static bool HasCurrentExecutable(string output, string protocol, string revision)
    {
        string observed;
        if(!ReadReady(output,protocol,out observed)||!string.Equals(revision,observed,StringComparison.Ordinal))return false;
        string raw=ReadSmallText(Path.Combine(output,ReadyFile));
        if(raw==null)return false;
        string[] parts=raw.TrimEnd('\r','\n').Replace("\r\n","\n").Split('\n');
        if(parts.Length!=3 || !parts[2].StartsWith("exe-sha256=",StringComparison.Ordinal))return false;
        string saved=parts[2].Substring("exe-sha256=".Length);
        return Valid(saved)&&string.Equals(saved,MeasureNativeExecutable(output),StringComparison.Ordinal);
    }

    internal static void WriteReady(string path, string protocol, string revision)
    {
        if (!Valid(revision)) throw new ArgumentException("Invalid build revision.", "revision");
        string hash=MeasureNativeExecutable(Path.GetDirectoryName(path));
        if(!Valid(hash))throw new IOException("Setup did not produce a valid Windows x64 Full Auto executable.");
        using (var outFile = new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.None))
        using (var writer = new StreamWriter(outFile, new UTF8Encoding(false, true)))
        {
            writer.WriteLine(protocol);
            writer.WriteLine("build-revision=" + revision);
            writer.WriteLine("exe-sha256=" + hash);
        }
    }

    internal static bool RealDirectory(string directory)
    {
        return Directory.Exists(directory) &&
            (File.GetAttributes(directory) & FileAttributes.ReparsePoint) == 0;
    }

    internal static string Commit(string staging, string output, bool replaceOwned, Func<string, bool> verifiedOutput)
    {
        string source = Path.GetFullPath(staging);
        string target = Path.GetFullPath(output);
        string parent = Path.GetDirectoryName(target);
        if (string.IsNullOrEmpty(parent) ||
            !string.Equals(Path.GetDirectoryName(source), parent, StringComparison.OrdinalIgnoreCase) ||
            !string.Equals(source, target + ".preparing", StringComparison.OrdinalIgnoreCase) ||
            !RealDirectory(parent) || !RealDirectory(source) || !verifiedOutput(source))
            throw new IOException("New Full Auto build was not validated; the previous installation was not replaced.");

        if (!Directory.Exists(target) && !File.Exists(target))
        {
            if (replaceOwned) throw new IOException("The old Full Auto installation changed while setup was running.");
            Directory.Move(source, target);
            return null;
        }
        if (!replaceOwned || !RealDirectory(target))
            throw new IOException("The setup folder has changed. No existing files were replaced.");

        string backup = target + ".previous-" + Guid.NewGuid().ToString("N");
        Directory.Move(target, backup);
        try
        {
            Directory.Move(source, target);
            return backup;
        }
        catch
        {
            // Never overwrite an unexpected new arrival. Tell the operator
            // exactly where the recoverable older install was left.
            if (!Directory.Exists(target) && !File.Exists(target))
            {
                try { Directory.Move(backup, target); }
                catch { throw new IOException("Setup could not restore the previous install automatically. It is preserved at " + backup + "."); }
            }
            else throw new IOException("The output changed during setup. The previous install is preserved at " + backup + ".");
            throw;
        }
    }
}

