using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;

internal static class FullAutoLocalFolders
{
    // Save data is under <data>/user; these siblings are intentional local
    // content. Run during setup/play preparation, never in the render loop.
    private const uint ReadAttributes = 0x80;
    private const uint ProtectAgainstRename = 0x1 | 0x2;
    private const uint Existing = 3;
    private const uint OpenReparsePoint = 0x00200000;
    private const uint BackupSemantics = 0x02000000;
    private const uint Directory = 0x10;
    private const uint ReparsePoint = 0x400;
    private const uint Offline = 0x1000;
    [StructLayout(LayoutKind.Sequential)]
    private struct FileInfo
    {
        public uint Attr;
        public uint CreationLow, CreationHigh, AccessLow, AccessHigh, WriteLow, WriteHigh;
        public uint Volume, SizeHigh, SizeLow, Links, IndexHigh, IndexLow;
    }
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    private static extern SafeFileHandle CreateFile(string path, uint access, uint share,
        IntPtr attributes, uint creation, uint flags, IntPtr templateFile);
    [DllImport("kernel32.dll", SetLastError=true)]
    private static extern bool GetFileInformationByHandle(SafeFileHandle file, out FileInfo info);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode)]
    private static extern uint GetDriveType(string root);
    private static bool HoldPlainDirectory(string folder,List<SafeFileHandle> held)
    {
        var file=CreateFile(folder,ReadAttributes,ProtectAgainstRename,IntPtr.Zero,Existing,
                            OpenReparsePoint|BackupSemantics,IntPtr.Zero);
        FileInfo info;
        if(file.IsInvalid||!GetFileInformationByHandle(file,out info)||
           (info.Attr&Directory)==0||(info.Attr&(ReparsePoint|Offline))!=0){
            file.Dispose();return false;
        }
        held.Add(file);return true;
    }
    private static bool Child(string parent,string name,List<SafeFileHandle> handles)
    {
        var child=Path.Combine(parent,name);
        if(!System.IO.Directory.Exists(child))System.IO.Directory.CreateDirectory(child);
        return HoldPlainDirectory(child,handles);
    }
    private static bool TryTree(string root,string parent,string leaf,List<SafeFileHandle> held)
    {
        try { return Child(root,parent,held)&&Child(Path.Combine(root,parent),leaf,held); }
        catch(ArgumentException) { return false; }
        catch(IOException) { return false; }
        catch(UnauthorizedAccessException) { return false; }
    }
    public static bool Ensure(string data)
    {
        if(string.IsNullOrWhiteSpace(data)||!Path.IsPathRooted(data))return false;
        var handles=new List<SafeFileHandle>();
        try {
            var intended=Path.GetFullPath(data);
            var root=Path.GetPathRoot(intended);
            if(root.Length!=3||root[1]!=':'||GetDriveType(root)!=3||intended.Length<=3||
               !HoldPlainDirectory(root,handles))return false;
            var current=root;
            foreach(var c in intended.Substring(root.Length).Split(new[]{'\\','/'},StringSplitOptions.RemoveEmptyEntries)) {
                if(c=="."||c==".."||c.EndsWith(".")||c.EndsWith(" ")||c.IndexOf(':')>=0||handles.Count>=65)return false;
                current=Path.Combine(current,c);
                if(!HoldPlainDirectory(current,handles))return false;
            }
            // Both are optional; an unsafe Music entry must not block the
            // unrelated DLC/Mods folder, and vice versa.
            bool music=TryTree(current,"Music","Playlists",handles);
            bool mods=TryTree(current,"DLC","Mods",handles);
            return music&&mods;
        }catch(ArgumentException) {return false;}
         catch(IOException) {return false;}
         catch(UnauthorizedAccessException) {return false;}
        finally {foreach(var handle in handles)handle.Dispose();}
    }
}
