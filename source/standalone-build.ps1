# Standalone entry point only. RecompLauncher calls its own manifest commands.
param([switch]$SkipUpdate,
    # Set by the game's "Update and Restart" button.
    [switch]$UpdateNow, [int]$WaitPid)
$skipAutomaticUpdate = $SkipUpdate -or $env:FULL_AUTO_SKIP_UPDATE -ceq '1'
$ErrorActionPreference = 'Stop'
# Native Windows PowerShell module must win even when launched from a pwsh parent.
$faSystemModules=Join-Path $PSHOME 'Modules'
$faOtherModules=@($env:PSModulePath -split [IO.Path]::PathSeparator | Where-Object { $_ -and $_ -ne $faSystemModules })
$env:PSModulePath=(@($faSystemModules)+$faOtherModules) -join [IO.Path]::PathSeparator
Import-Module (Join-Path $faSystemModules 'Microsoft.PowerShell.Utility/Microsoft.PowerShell.Utility.psd1') -ErrorAction Stop

$baseVersion = [version]'1.3.0'
# Stable release: updates to newer stable releases only. Beta distributions set this to $true.
$followBeta = $false
$homeDir = Join-Path $env:LOCALAPPDATA 'FullAuto-Recomp'
$versions = Join-Path $homeDir 'updates'
$inputFile = Join-Path $homeDir 'inputs.json'
$lock = $null
. (Join-Path $PSScriptRoot 'tools/standalone-install.ps1')
function Select-Input([string]$Title, [string]$Filter) {
    $dialog = New-Object Windows.Forms.OpenFileDialog
    try {
        $dialog.Title = $Title
        $dialog.Filter = $Filter
        $dialog.CheckFileExists = $true
        if ($dialog.ShowDialog() -eq 'OK') { return $dialog.FileName }
    } finally { $dialog.Dispose() }
}
function Add-FullAutoDesktopShortcut {
  param(
    [Parameter(Mandatory)][string]$Command,
    [Parameter(Mandatory)][string[]]$Names,
    [Parameter(Mandatory)][string]$Description,
    [string]$Bundle = $PSScriptRoot,
    [string]$Desktop = [Environment]::GetFolderPath([Environment+SpecialFolder]::DesktopDirectory)
  )
  try {
    if (!$Desktop -or !(Test-Path -LiteralPath $Desktop -PathType Container)) { return $null }
    $target = Join-Path $Bundle $Command
    if (!(Test-Path -LiteralPath $target -PathType Leaf)) { return $null }
    $shell = New-Object -ComObject WScript.Shell
    function Test-OwnedShortcut($Shortcut) {
      if ($Shortcut.Arguments -or [IO.Path]::GetFileName($Shortcut.TargetPath) -ine $Command) { return $false }
      if ($Shortcut.TargetPath -ieq $target) { return $true }
      $oldFolder = Split-Path -Parent $Shortcut.TargetPath
      if (!$oldFolder -or $oldFolder -like '\\*') { return $false }
      try {
        $manifest = Get-Content -LiteralPath (Join-Path $oldFolder 'recomplauncher.json') -Raw -Encoding UTF8 | ConvertFrom-Json
        return $manifest.name -ieq 'Full Auto (Xbox 360)' -and $manifest.start.program -icontains 'full_auto_prepare.exe'
      } catch { return $false }
    }
    foreach ($name in $Names) {
      $link = Join-Path $Desktop ($name + '.lnk')
      $exists = Test-Path -LiteralPath $link
      if ($exists -and !(Test-Path -LiteralPath $link -PathType Leaf)) { continue }
      $shortcut = $shell.CreateShortcut($link)
      if ($exists) {
        if ($shortcut.TargetPath -ieq $target -and !$shortcut.Arguments) { return $name }
        if (!(Test-OwnedShortcut $shortcut)) { continue }
      }
      $shortcut.TargetPath = $target
      $shortcut.WorkingDirectory = $Bundle
      $shortcut.Description = $Description
      $shortcut.Save()
      return $name
    }
  } catch {
    Write-Warning "Could not add the $($Names[0]) desktop shortcut. Open $Command from the extracted folder instead."
  }
  return $null
}

try {
    $prep = Join-Path $PSScriptRoot 'full_auto_prepare.exe'
    if (!(Test-Path -LiteralPath $prep -PathType Leaf)) { throw 'Extract the complete Windows ZIP before running Start Full Auto.cmd.' }
    New-Item -ItemType Directory -Path $homeDir,$versions -Force | Out-Null
    try { $lock = [IO.File]::Open((Join-Path $homeDir 'setup.lock'),'OpenOrCreate','ReadWrite','None') }
    catch [IO.IOException] { throw 'Full Auto standalone setup is already running.' }
    $state = $null
    if (Test-Path -LiteralPath $inputFile -PathType Leaf) {
        try { $state = Get-Content -LiteralPath $inputFile -Raw | ConvertFrom-Json }
        catch { Write-Warning 'Could not read saved setup paths. An existing installation can still play.' }
    }
    $tag = "v$baseVersion"
    $base = Join-Path $homeDir "prepared-$tag"
    $out = $base
    $current = $baseVersion
    $currentBeta = $followBeta
    $bundle = $PSScriptRoot
    if (!$skipAutomaticUpdate -and ($installedUpdate = Get-FullAutoReadyUpdate -Root $versions -BaseVersion $baseVersion -BaseIsBeta:$followBeta)) {
        $current = $installedUpdate.Version
        $currentBeta = $installedUpdate.Beta
        $out = $installedUpdate.Output
        $prep = $installedUpdate.Preparer
        $bundle = $installedUpdate.Bundle
    }
    if ($UpdateNow) {
        if ($WaitPid) { Wait-Process -Id $WaitPid -Timeout 60 -ErrorAction SilentlyContinue }
        if (!$skipAutomaticUpdate -and $state.Game -and $state.Update) {
            Write-Host 'Updating Full Auto. Keep this window open; the game restarts when it is ready.'
            Write-Host "Progress is written to $(Join-Path $versions 'update.log')"
            $updateNowArgs = @{ Root = $versions; Game = [string]$state.Game; Update = [string]$state.Update
                                CurrentVersion = [string]$current; CurrentIsBeta = $currentBeta; Now = $true }
            & (Join-Path $PSScriptRoot 'tools/standalone-update.ps1') @updateNowArgs
            if ($ready = Get-FullAutoReadyUpdate -Root $versions -BaseVersion $baseVersion -BaseIsBeta:$followBeta) {
                $current = $ready.Version; $currentBeta = $ready.Beta; $out = $ready.Output
                $prep = $ready.Preparer; $bundle = $ready.Bundle
            }
        }
    }
    # Lets the game offer "Update and Restart" on a standalone install.
    if (!$skipAutomaticUpdate -and $env:RECOMPLAUNCHER -cne '1') { $env:FULL_AUTO_UPDATE_SCRIPT = $PSCommandPath }
    else { $env:FULL_AUTO_UPDATE_SCRIPT = $null }
    # Keep config, saves, cache, and logs out of the versioned build folders.
    $env:FULL_AUTO_STANDALONE_DATA = $homeDir
    $justBuilt = $false
    if (!(Test-FullAutoBuildReady $out $prep)) {
        Add-Type -AssemblyName System.Windows.Forms
        $game = if ($state.Game -and (Test-Path -LiteralPath $state.Game -PathType Leaf)) { [string]$state.Game }
                else { Select-Input 'Select your Full Auto ISO or SVOD header (keep its .data folder beside it)' 'ISO or .svod files (*.iso;*.svod)|*.iso;*.svod|Games on Demand header (often no extension)|*.*' }
        if (!$game) { exit 0 }
        $update = if ($state.Update -and (Test-Path -LiteralPath $state.Update -PathType Leaf)) { [string]$state.Update }
                  else { Select-Input 'Select your Full Auto Title Update 1' 'Xbox 360 title update (*.*)|*.*' }
        if (!$update) { exit 0 }
        $argsForPrep = @('--standalone-setup',"--game=$game","--update=$update","--out=$out")
        # The revision-aware preparer owns the commit. Moving $out here
        # first would strand a playable legacy build if preparation failed.
        $setupLogs = Join-Path $homeDir 'setup-logs'
        New-Item -ItemType Directory -Path $setupLogs -Force | Out-Null
        $log = Join-Path $setupLogs ("setup-" + (Get-Date -Format 'yyyyMMdd-HHmmss') + ".log")
        $savedErrorAction = $ErrorActionPreference
        try {
            $ErrorActionPreference = 'Continue'
            Write-Host 'Building your copy of Full Auto. This may take a couple minutes to complete. If build tools are missing, setup will ask before installing them.'
            & $prep @argsForPrep 2>&1 | Tee-Object -FilePath $log | Out-Host
            $code = $LASTEXITCODE
        } finally { $ErrorActionPreference = $savedErrorAction }
        if ($code -ne 0 -or !(Test-FullAutoBuildReady $out $prep)) {
            Write-Host "Setup log: $log"
            throw "Local setup did not finish (exit $code). Share the setup log if you need help."
        }
        $state = [pscustomobject]@{ Game = $game; Update = $update }
        $stateTemp = "$inputFile.$([guid]::NewGuid().ToString('N')).tmp"
        try {
            $state | ConvertTo-Json | Set-Content -LiteralPath $stateTemp -Encoding UTF8
            if ([IO.File]::Exists($inputFile)) { [IO.File]::Replace($stateTemp, $inputFile, "$stateTemp.bak") }
            else { [IO.File]::Move($stateTemp, $inputFile) }
        } catch {
            Write-Warning 'Could not save setup paths for automatic updates. Full Auto can still play.'
        } finally {
            if ([IO.File]::Exists($stateTemp)) { Remove-Item -LiteralPath $stateTemp -ErrorAction SilentlyContinue }
            if ([IO.File]::Exists($inputFile) -and [IO.File]::Exists("$stateTemp.bak")) {
                Remove-Item -LiteralPath "$stateTemp.bak" -ErrorAction SilentlyContinue
            }
        }
        $justBuilt = $true
    }
    $playShortcut = Add-FullAutoDesktopShortcut -Command 'Start Full Auto.cmd' -Names @('Full Auto (2006)','Full Auto (2006) - Standalone') -Description 'Play Full Auto (2006)'
    $settingsShortcut = Add-FullAutoDesktopShortcut -Command 'Full Auto Settings.cmd' -Names @('Full Auto Settings','Full Auto Settings - Standalone') -Description 'Change Full Auto standalone game settings'
    if ($justBuilt) {
        $next = if ($playShortcut) { "Play from the $playShortcut desktop shortcut." } else { 'Play from Start Full Auto.cmd.' }
        $next += if ($settingsShortcut) { " Change options from the $settingsShortcut desktop shortcut." } else { ' Change options from Full Auto Settings.cmd.' }
        [void][Windows.Forms.MessageBox]::Show(
            "Full Auto is ready. Click OK to play.`r`n`r`n$next",
            'Full Auto setup complete', 'OK', 'Information')
    }
    # Start the update check in a separate process before launching the game. No input paths
    # leave this PC; they are passed to the local setup executable only.
    if (!$UpdateNow -and !$skipAutomaticUpdate -and $env:RECOMPLAUNCHER -cne "1" -and $state.Game -and $state.Update) {
        $updater = Join-Path $bundle 'tools/standalone-update.ps1'
        if (!(Test-Path -LiteralPath $updater -PathType Leaf)) { $updater = Join-Path $PSScriptRoot 'tools/standalone-update.ps1' }
        $ps = Join-Path $PSHOME 'powershell.exe'
        $updateArgs = '-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "{0}" -Root "{1}" -Game "{2}" -Update "{3}" -CurrentVersion "{4}"' -f $updater,$versions,$state.Game,$state.Update,$current
        if ($currentBeta) { $updateArgs += ' -CurrentIsBeta' }
        try { Start-Process -FilePath $ps -ArgumentList $updateArgs -WindowStyle Hidden }
        catch { Write-Warning 'Could not start the update check. Full Auto will still launch.' }
    }
    $lock.Dispose()
    $lock = $null
    # Start the game with no console of its own, then let this window close. A start that fails
    # straight away is reported in a box, since there is no window left to read.
    $start = New-Object Diagnostics.ProcessStartInfo -Property @{
        FileName = $prep; Arguments = "--play `"--out=$out`""; UseShellExecute = $false; CreateNoWindow = $true }
    $play = [Diagnostics.Process]::Start($start)
    if ($play.WaitForExit(8000) -and $play.ExitCode -ne 0) {
        Add-Type -AssemblyName System.Windows.Forms
        [void][Windows.Forms.MessageBox]::Show("Full Auto could not start (exit $($play.ExitCode)).",
            'Full Auto', 'OK', 'Error')
        exit $play.ExitCode
    }
    exit 0
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    exit 1
} finally {
    if ($lock) { $lock.Dispose() }
}
