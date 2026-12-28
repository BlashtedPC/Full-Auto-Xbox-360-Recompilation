[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$GeneratedRoot,
    [Parameter(Mandatory)][string]$Plan,
    [switch]$VerifyOnly
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$rootItem = Get-Item -LiteralPath $GeneratedRoot
if (!$rootItem.PSIsContainer -or ($rootItem.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw 'Full Auto generated root is not an ordinary local directory.'
}
$root = $rootItem.FullName
$planFile = Get-Item -LiteralPath $Plan
if ($planFile.PSIsContainer -or ($planFile.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw 'Callback plan is not a local ordinary file.'
}
$utf8 = [Text.UTF8Encoding]::new($false, $true)
$digester = [Security.Cryptography.SHA256]::Create()
function Hash-Bytes([byte[]]$Bytes) {
    return [BitConverter]::ToString($digester.ComputeHash($Bytes)).Replace('-', '').ToLowerInvariant()
}
$pending = [Collections.Generic.List[object]]::new()
$staged = [Collections.Generic.List[object]]::new()
$written = [Collections.Generic.List[object]]::new()
$cleanup = [Collections.Generic.List[string]]::new()
try {
    # Decode the very byte snapshot that passed the revision check.
    $planBytes = [IO.File]::ReadAllBytes($planFile.FullName)
    if ((Hash-Bytes $planBytes) -cne '77728fa469f8c46c64d99862840bcd755b836d4df12b75ed3d92b9e2bc7c6280') {
        throw 'Unexpected exact Full Auto 0.16 callback plan.'
    }
    $text = $utf8.GetString($planBytes)
    if ($text.Length -gt 0 -and $text[0] -eq [char]0xFEFF) { $text = $text.Substring(1) }
    $doc = ConvertFrom-Json -InputObject $text
    if ($doc.schema -ne 1 -or $doc.sdk_version -cne '0.16.0') {
        throw 'Unsupported Full Auto callback plan.'
    }
    $units = @($doc.units.PSObject.Properties)
    $expectedUnits = @(
        'full_auto_recomp.100.cpp',
        'full_auto_recomp.13.cpp',
        'full_auto_recomp.15.cpp',
        'full_auto_recomp.23.cpp',
        'full_auto_recomp.25.cpp',
        'full_auto_recomp.26.cpp',
        'full_auto_recomp.30.cpp',
        'full_auto_recomp.31.cpp',
        'full_auto_recomp.38.cpp',
        'full_auto_recomp.4.cpp',
        'full_auto_recomp.40.cpp',
        'full_auto_recomp.50.cpp',
        'full_auto_recomp.52.cpp',
        'full_auto_recomp.56.cpp',
        'full_auto_recomp.57.cpp',
        'full_auto_recomp.6.cpp',
        'full_auto_recomp.62.cpp',
        'full_auto_recomp.66.cpp',
        'full_auto_recomp.67.cpp',
        'full_auto_recomp.71.cpp',
        'full_auto_recomp.72.cpp',
        'full_auto_recomp.74.cpp',
        'full_auto_recomp.75.cpp',
        'full_auto_recomp.77.cpp',
        'full_auto_recomp.79.cpp',
        'full_auto_recomp.8.cpp',
        'full_auto_recomp.87.cpp',
        'full_auto_recomp.88.cpp',
        'full_auto_recomp.91.cpp',
        'full_auto_recomp.95.cpp'
    )
    $actualUnits = @($units | ForEach-Object Name | Sort-Object)
    if ($units.Count -ne 30 -or (@($expectedUnits | Sort-Object) -join '|') -cne ($actualUnits -join '|')) {
        throw 'Incomplete or unexpected Full Auto callback unit set.'
    }
    foreach ($unit in $units) {
        if ($unit.Name -cnotmatch '^full_auto_recomp\.\d+\.cpp$') { throw 'Unexpected callback target.' }
        $path = Join-Path $root $unit.Name
        $item = Get-Item -LiteralPath $path
        if ($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $item.DirectoryName -ine $root) {
            throw ('Callback input is not a local generated file: ' + $unit.Name)
        }
        $old = [IO.File]::ReadAllBytes($path)
        $hash = Hash-Bytes $old
        $row = $unit.Value
        if ($hash -ceq $row.patched_sha256) { continue }
        if ($VerifyOnly) { throw ('Callback was not retained by the build: ' + $unit.Name) }
        if ($hash -cne $row.stock_sha256) {
            throw ('Unsupported Full Auto codegen output in ' + $unit.Name + '. Check the game input and SDK version.')
        }
        $memory = [IO.MemoryStream]::new($old,$false)
        $reader = [IO.StreamReader]::new($memory,$utf8,$true)
        $lines = [Collections.Generic.List[string]]::new()
        try {
            while ($null -ne ($lineIn = $reader.ReadLine())) { $lines.Add($lineIn) }
        } finally {
            $reader.Dispose()
        }
        $out = [Collections.Generic.List[string]]::new($lines.Count + 16)
        $cursor = 0
        foreach ($edit in $row.edits) {
            $at = [int]$edit.offset
            $cut = [int]$edit.remove_count
            if ($at -lt $cursor -or $cut -lt 0 -or $at + $cut -gt $lines.Count) { throw 'Invalid Full Auto callback position.' }
            while ($cursor -lt $at) { $out.Add($lines[$cursor]); $cursor++ }
            foreach ($line in $edit.insert_lines) {
                if ($line -isnot [string] -or $line.IndexOfAny([char[]]@([char]0,[char]10,[char]13)) -ge 0) {
                    throw 'Invalid Full Auto callback line.'
                }
                $out.Add($line)
            }
            $cursor += $cut
        }
        while ($cursor -lt $lines.Count) { $out.Add($lines[$cursor]); $cursor++ }
        $ending = switch -CaseSensitive ($row.line_ending) {
            'lf' { "`n" }
            'crlf' { "`r`n" }
            default { throw 'Unsupported Full Auto callback line ending.' }
        }
        $new = $utf8.GetBytes([string]::Join($ending, $out) + $ending)
        if ((Hash-Bytes $new) -cne $row.patched_sha256) { throw ('Unexpected authored callback output in ' + $unit.Name) }
        $pending.Add([pscustomobject]@{ Path=$path; Before=$hash; After=$new })
    }
    foreach ($entry in $pending) {
        $tmp = Join-Path $root ('.fullauto-new-' + [Guid]::NewGuid().ToString('N'))
        $backup = Join-Path $root ('.fullauto-rollback-' + [Guid]::NewGuid().ToString('N'))
        $cleanup.Add($tmp); $cleanup.Add($backup)
        [IO.File]::WriteAllBytes($tmp,$entry.After)
        $staged.Add([pscustomobject]@{ Target=$entry.Path; Before=$entry.Before; Temp=$tmp; Backup=$backup })
    }
    foreach ($entry in $staged) {
        if ((Hash-Bytes ([IO.File]::ReadAllBytes($entry.Target))) -cne $entry.Before) {
            throw 'Full Auto generated sources changed while preparing callbacks.'
        }
        [IO.File]::Replace($entry.Temp,$entry.Target,$entry.Backup)
        $written.Add($entry)
    }
} catch {
    for ($i = $written.Count-1; $i -ge 0; $i--) {
        $entry = $written[$i]
        if ([IO.File]::Exists($entry.Backup)) { [IO.File]::Replace($entry.Backup,$entry.Target,$null) }
    }
    throw
} finally {
    foreach ($path in $cleanup) { if ([IO.File]::Exists($path)) { [IO.File]::Delete($path) } }
    $digester.Dispose()
}
Write-Output ("Full Auto 0.16 callbacks verified. Updated {0} of {1} units." -f $written.Count,$units.Count)

