function Test-FullAutoBuildReady([string]$Folder, [string]$Preparer) {
  if (!(Test-Path -LiteralPath (Join-Path $Folder 'install-ready.txt') -PathType Leaf)) { return $false }
  $savedErrorAction = $ErrorActionPreference
  try {
    $ErrorActionPreference = 'Continue'
    & $Preparer --check-ready "--out=$Folder" 2>&1 | Out-Null
    return ($LASTEXITCODE -eq 0)
  } finally { $ErrorActionPreference = $savedErrorAction }
}

function Get-FullAutoReadyUpdate {
  param([string]$Root, [version]$BaseVersion, [switch]$BaseIsBeta)
  $current = $BaseVersion
  $currentBeta = [bool]$BaseIsBeta
  $selected = $null
  foreach ($folder in Get-ChildItem -LiteralPath $Root -Directory -ErrorAction SilentlyContinue) {
    if ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint) { continue }
    if ($folder.Name -cnotmatch '^v(?<number>(?:0|[1-9][0-9]{0,5})\.(?:0|[1-9][0-9]{0,5})\.(?:0|[1-9][0-9]{0,5}))(?<channel>-beta|-stable)?$') { continue }
    $version = [version]$Matches.number
    # Old numeric ready folders do not prove whether the result was stable.
    $beta = $Matches.channel -cne '-stable'
    if ($beta -and !$BaseIsBeta) { continue }
    if ($version -lt $current -or ($version -eq $current -and (!$currentBeta -or $beta))) { continue }
    $marker = Join-Path $folder.FullName 'update-ready.txt'
    $output = Join-Path $folder.FullName 'prepared'
    $bundle = Join-Path $folder.FullName 'tools'
    $preparer = Join-Path $bundle 'full_auto_prepare.exe'
    if (!(Test-Path -LiteralPath $marker -PathType Leaf) -or
        (Get-Item -LiteralPath $marker -Force).Length -gt 128 -or
        (Get-Content -LiteralPath $marker -Raw).Trim() -cne $folder.Name -or
        !(Test-Path -LiteralPath $preparer -PathType Leaf) -or
        !(Test-FullAutoBuildReady $output $preparer)) { continue }
    $current = $version
    $currentBeta = $beta
    $selected = [pscustomobject]@{ Version = $version; Beta = $beta; Output = $output; Bundle = $bundle; Preparer = $preparer }
  }
  return $selected
}
