# Inspect a downloaded tools ZIP before extracting or running it.
function Assert-FullAutoWindowsToolsArchive {
  param([Parameter(Mandatory)][string]$Archive)
  Add-Type -AssemblyName System.IO.Compression.FileSystem
  $zip = [IO.Compression.ZipFile]::OpenRead($archive)
  try {
    $seen = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $bytes = 0L
    $executables = @()
    if ($zip.Entries.Count -gt 20000) { throw 'Too many files in the tools ZIP.' }
    foreach ($entry in $zip.Entries) {
      $path = $entry.FullName.TrimEnd('/')
      if (!$path -or $path.StartsWith('/') -or $path -match '[\x00-\x1f<>:"|?*\\]' -or
          $path -match '(^|/)(?:[^/]*[. ](?=/|$)|CON(?:\.|/|$)|PRN(?:\.|/|$)|AUX(?:\.|/|$)|NUL(?:\.|/|$)|(?:COM|LPT)[1-9](?:\.|/|$))|//' -or !$seen.Add($path) -or
          ($entry.ExternalAttributes -band 0xF0000000) -eq 0xA0000000) {
        throw 'The tools ZIP contains an invalid path or link.'
      }
      if ($path -match '(^|/)(generated|Game|TitleUpdate|DLC)(/|$)|(^|/)TU_[^/]+$|(?:^|/)README(?:\.|/|$)|(^|/)full_auto\.exe$|\.(xex|xexp|xzp|iso|xiso|stfs|xpr|xma|xwb|xsb|wmv|obj|pdb|pix|psc|psx)$') {
        throw 'The update is not a tools-only package.'
      }
      if ($path -match '\.exe$') { $executables += $path }
      $bytes += $entry.Length
      if ($bytes -gt 536870912) { throw 'The unpacked tools ZIP exceeds the update size limit.' }
    }
    if ($executables.Count -ne 2 -or 'full_auto_prepare.exe' -cnotin $executables -or
        'tools/sdk/bin/rexglue.exe' -cnotin $executables) {
      throw 'The update must contain only the Full Auto setup and ReXGlue executables.'
    }
  } finally { $zip.Dispose() }

  return
}
