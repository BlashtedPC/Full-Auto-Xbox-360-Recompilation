param(
  [Parameter(Mandatory)][string]$Root,
  [Parameter(Mandatory)][string]$Game,
  [Parameter(Mandatory)][string]$Update,
  [Parameter(Mandatory)][string]$CurrentVersion,
  # Retain the argument for older Play wrappers. Automatic checks always select stable releases.
  [switch]$AllowBeta,
  [switch]$CurrentIsBeta,
  # "Update and Restart" checks right away instead of once a day.
  [switch]$Now
)
# RecompLauncher owns updates for installs it starts. Do not touch standalone state.
if ($env:RECOMPLAUNCHER -ceq '1' -or $env:FULL_AUTO_SKIP_UPDATE -ceq '1') { return }
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'select-full-auto-release.ps1')
. (Join-Path $PSScriptRoot 'windows-tools-archive-check.ps1')
$Root = [IO.Path]::GetFullPath($Root)
if (!(Test-Path -LiteralPath $Game -PathType Leaf) -or !(Test-Path -LiteralPath $Update -PathType Leaf)) { return }
New-Item -ItemType Directory -Path $Root -Force | Out-Null
$log = Join-Path $Root 'update.log'
$stamp = Join-Path $Root 'last-attempt.txt'
$lock = $null
$stage = $null
try {
  # Do not allow overlapping background builds for this installation.
  try {
    $lock = [IO.File]::Open((Join-Path $Root 'update.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
  } catch [IO.IOException] { return }

  if (!$Now -and (Test-Path -LiteralPath $stamp -PathType Leaf)) {
    $last = (Get-Item -LiteralPath $stamp).LastWriteTimeUtc
    $now = [DateTime]::UtcNow
    if ($last -le $now -and ($now - $last).TotalHours -lt 24) { return }
  }
  Set-Content -LiteralPath $stamp -Value ([DateTime]::UtcNow.ToString('o'))
  Set-Content -LiteralPath $log -Value ('Checking for a standalone update at ' + [DateTime]::UtcNow.ToString('o'))

  [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
  $repo = 'BlashtedPC/Full-Auto-Xbox-360-Recompilation'
  $headers = @{ Accept = 'application/vnd.github+json'; 'User-Agent' = 'FullAuto-Recomp-Standalone' }
  $releases = @(Invoke-RestMethod -UseBasicParsing -TimeoutSec 10 -Headers $headers -Uri "https://api.github.com/repos/$repo/releases?per_page=20")
  # Windows PowerShell can return a JSON array as one pipeline object.
  if ($releases.Count -eq 1 -and $releases[0] -is [array]) { $releases = $releases[0] }
  $selected = Select-FullAutoStandaloneRelease -Releases $releases -CurrentVersion ([version]$CurrentVersion) -CurrentIsBeta:$CurrentIsBeta -AllowBeta:($Now -and $CurrentIsBeta)
  if ($null -eq $selected) { return }
  $tag = $selected.LocalTag
  $url = $selected.Url
  $asset = $selected.Asset
  $final = Join-Path $Root $tag
  if (Test-Path -LiteralPath (Join-Path $final 'update-ready.txt')) { return }
  if (Test-Path -LiteralPath $final) { throw 'A previous update attempt left an incomplete folder.' }

  $stage = (New-Item -ItemType Directory -Path (Join-Path $Root ('.staging-' + [guid]::NewGuid().ToString('N')))).FullName
  $archive = Join-Path $stage 'release.zip'
  $bundle = Join-Path $stage 'tools'
  $ProgressPreference = 'SilentlyContinue'
  Invoke-WebRequest -UseBasicParsing -TimeoutSec 120 -Headers $headers -Uri $url -OutFile $archive
  if ((Get-Item -LiteralPath $archive).Length -ne [long]$asset.size -or
      (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne ([string]$asset.digest).Substring(7)) {
    throw 'The downloaded ZIP did not match the GitHub release checksum.'
  }

  Assert-FullAutoWindowsToolsArchive -Archive $archive

  [IO.Compression.ZipFile]::ExtractToDirectory($archive, $bundle)
  $prep = Join-Path $bundle 'full_auto_prepare.exe'
  foreach ($required in 'full_auto_prepare.exe', 'recomplauncher.json', 'Start Full Auto.cmd',
      'Full Auto Settings.cmd', 'tools/standalone-settings.ps1') {
    if (!(Test-Path -LiteralPath (Join-Path $bundle $required) -PathType Leaf)) {
      throw "The tools ZIP is missing $required."
    }
  }
  Remove-Item -LiteralPath $archive
  $build = Join-Path $stage 'prepared'
  Add-Content -LiteralPath $log -Value "Building $tag locally."
  # Reuse the original ISO and TU1 on disk, never downloading either.
  # The prep tool still validates both and must not install build tools silently.
  $ErrorActionPreference = 'Continue'
  & $prep "--game=$game" "--update=$Update" "--out=$build" 2>&1 |
    Out-File -LiteralPath $log -Encoding utf8 -Append
  $code = $LASTEXITCODE
  $ErrorActionPreference = 'Stop'
  if ($code -eq 0) {
    $ErrorActionPreference = 'Continue'
    & $prep --check-ready "--out=$build" 2>&1 | Out-File -LiteralPath $log -Encoding utf8 -Append
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
  }
  if ($code -ne 0) {
    throw "Update build failed (exit $code); keeping the current installation."
  }
  Set-Content -LiteralPath (Join-Path $stage 'update-ready.txt') -Value $tag
  [IO.Directory]::Move($stage, $final)
  $stage = $null
  Add-Content -LiteralPath $log -Value "$tag is ready for the next launch."
} catch {
  Add-Content -LiteralPath $log -Value ("Update skipped: " + $_.Exception.Message)
} finally {
  if ($stage -and (Test-Path -LiteralPath $stage -PathType Container)) {
    $owner = Get-Item -LiteralPath $stage -Force
    if ($owner.Parent.FullName -ieq $Root.TrimEnd('\', '/') -and $owner.Name -cmatch '^\.staging-[0-9a-f]{32}$' -and
        !($owner.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
      Remove-Item -LiteralPath $owner.FullName -Recurse -Force -ErrorAction SilentlyContinue
    }
  }
  if ($lock) { $lock.Dispose() }
}
