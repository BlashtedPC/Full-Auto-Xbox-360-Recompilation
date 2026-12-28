param([switch]$FunctionsOnly)
$ErrorActionPreference = 'Stop'
$script:FullAutoManifest = Join-Path (Split-Path -Parent $PSScriptRoot) 'recomplauncher.json'
$script:Utf8 = New-Object Text.UTF8Encoding($false, $true)
$script:Invariant = [Globalization.CultureInfo]::InvariantCulture
$script:Pair = '^\s*(?<key>[A-Za-z0-9_-]+)\s*=\s*(?<value>"(?:[^"\\]|\\.)*"|''[^'']*''|[^#\s]+)(?<tail>\s*(?:#.*)?)$'

function Convert-FullAutoDefaults($Setting) {
  $map = @{}
  foreach ($p in $Setting.defaults.PSObject.Properties) {
    $value = [string]$p.Value
    if ($Setting.bindings -and !$value.StartsWith('"')) {
      $value = ConvertTo-Json -InputObject $value -Compress
    }
    $map[$p.Name] = $value
  }
  $map
}

function Get-FullAutoDefinitions {
  $manifest = Get-Content -LiteralPath $script:FullAutoManifest -Raw -Encoding UTF8 | ConvertFrom-Json
  $settings = @($manifest.settings)
  if (!$settings.Count -or !$settings[0]) { throw 'The Full Auto settings list is missing. Extract the entire Windows ZIP and try again.' }
  foreach ($s in $settings) {
    if (!$s.choices -and !$s.slider -and !$s.bindings) { throw "Unsupported settings control: $($s.id)" }
  }
  $settings
}

$script:Table = '^\s*\[(?<name>[A-Za-z0-9_-]+(?:\.[A-Za-z0-9_-]+)*)\]\s*(?:#.*)?$'

function Get-FullAutoProfilePath {
  Join-Path $env:LOCALAPPDATA 'FullAuto-Recomp\full_auto.toml'
}

function Get-FullAutoDlcModsPath {
  Join-Path (Split-Path -Parent (Get-FullAutoProfilePath)) 'DLC\Mods'
}

function Read-FullAutoProfile([string]$Text, [hashtable]$Known) {
  $values = @{}
  $section = ''
  foreach ($line in ($Text -split '\r?\n')) {
    if ($line -match '^\s*(#|$)') { continue }
    if ($line -match '"""|\x27{3}') {
      throw 'The settings file contains multiline TOML. No settings were changed.'
    }
    if ($line -match $script:Table) { $section = $Matches.name; continue }
    if ($line -match '^\s*\[') { throw 'The settings file contains an unsupported TOML table. No settings were changed.' }
    if ($line -match $script:Pair) {
      $key = if ($section) { "$section/$($Matches.key)" } else { $Matches.key }
      if ($Known.ContainsKey($key)) {
        if ($values.ContainsKey($key)) { throw "The settings file has more than one $key entry. No settings were changed." }
        $values[$key] = $Matches.value
      }
    } elseif ($line -match '^\s*(?<dotkey>[A-Za-z0-9_.-]+)\s*=') {
      $key = $Matches.dotkey
      if ($key.Contains('.')) {
        $pos = $key.LastIndexOf('.')
        $group = if ($section) { "$section.$($key.Substring(0, $pos))" } else { $key.Substring(0, $pos) }
        if ($Known.ContainsKey("$group/$($key.Substring($pos + 1))")) {
          throw 'The settings file uses dotted assignments for a managed option. No settings were changed.'
        }
      }
    }
  }
  $values
}

function Merge-FullAutoProfile([string]$Text, [hashtable]$Changes) {
  $null = Read-FullAutoProfile $Text $Changes
  $todo = @{} + $Changes
  $lines = New-Object 'System.Collections.Generic.List[string]'
  $section = ''
  foreach ($line in ($Text -split '\r?\n')) {
    if ($line -match $script:Table) {
      $next = $Matches.name
      if ($section) {
        foreach ($key in @($todo.Keys | Where-Object { ($_ -split '/', 2)[0] -ceq $section } | Sort-Object)) {
          $lines.Add("$($key.Split('/')[-1]) = $($todo[$key])")
          $todo.Remove($key)
        }
      }
      $section = $next
    }
    if ($section -and $line -match $script:Pair -and $todo.ContainsKey("$section/$($Matches.key)")) {
      $name = $Matches.key
      $key = "$section/$name"
      $lines.Add("$name = $($todo[$key])$($Matches.tail)")
      $todo.Remove($key)
    } else { $lines.Add($line) }
  }
  if ($section) {
    foreach ($key in @($todo.Keys | Where-Object { ($_ -split '/', 2)[0] -ceq $section } | Sort-Object)) {
      $lines.Add("$($key.Split('/')[-1]) = $($todo[$key])")
      $todo.Remove($key)
    }
  }
  foreach ($group in @($todo.Keys | Group-Object { ($_ -split '/', 2)[0] } | Sort-Object Name)) {
    if ($group.Name -notmatch '^[A-Za-z0-9_-]+(?:\.[A-Za-z0-9_-]+)*$') { throw 'Invalid settings table in manifest.' }
    $lines.Add('')
    $lines.Add("[$($group.Name)]")
    foreach ($key in @($group.Group | Sort-Object)) {
      $name = $key.Split('/')[-1]
      if ($name -notmatch '^[A-Za-z0-9_-]+$') { throw 'Invalid option key in manifest.' }
      $lines.Add("$name = $($todo[$key])")
    }
  }
  ($lines -join [Environment]::NewLine).Trim([char[]]@(13, 10)) + [Environment]::NewLine
}

function Save-FullAutoProfile([string]$Path, [string]$Expected, [string]$Text) {
  $dir = Split-Path -Parent $Path
  [IO.Directory]::CreateDirectory($dir) | Out-Null
  $lockPath = Join-Path $dir 'settings.lock'
  $lock = [IO.File]::Open($lockPath, [IO.FileMode]::OpenOrCreate, [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)
  $temp = Join-Path $dir ([guid]::NewGuid().ToString('N') + '.tmp')
  try {
    if (Get-Process -Name 'full_auto' -ErrorAction SilentlyContinue) {
      throw 'Close Full Auto, then click Save Settings again.'
    }
    $now = if ([IO.File]::Exists($Path)) { [IO.File]::ReadAllText($Path, $script:Utf8) } else { '' }
    if ($now -cne $Expected) { throw 'Settings changed while this window was open. Reopen Full Auto Settings before saving.' }
    [IO.File]::WriteAllText($temp, $Text, $script:Utf8)
    if ([IO.File]::Exists($Path)) { [IO.File]::Replace($temp, $Path, "$Path.bak") }
    else { [IO.File]::Move($temp, $Path) }
  } finally {
    $lock.Dispose()
    if ([IO.File]::Exists($temp)) { [IO.File]::Delete($temp) }
  }
}

function ConvertFrom-FullAutoBinding([string]$Literal) {
  if ($Literal.Length -lt 2) { return '' }
  if ($Literal.StartsWith("'")) { return $Literal.Substring(1, $Literal.Length - 2) }
  # Key names don't contain escapes. Reject a value we cannot safely show.
  if ($Literal -notmatch '^"(?<binding>[A-Za-z0-9+, _-]*)"$') {
    throw 'The existing keyboard binding cannot be read. No settings were changed.'
  }
  $Matches.binding
}

function Get-FullAutoKeyNames {
  'Space','Return','Tab','Escape','Backspace','Left','Right','Up','Down','Shift','Control','Alt',
  'Delete','Insert','Home','End','PageUp','PageDown','PrintScreen','Pause','CapsLock','NumLock','ScrollLock',
  'LMB','RMB','MMB','Backtick','Minus','Plus','Comma','Period','Semicolon','Slash','Backslash','LBracket','RBracket','Quote',
  'NumpadEnter','NumpadPlus','NumpadMinus','NumpadStar','NumpadSlash'
  65..90 | ForEach-Object { [string][char]$_ }
  0..9 | ForEach-Object { [string]$_; "Numpad$_" }
  1..24 | ForEach-Object { "F$_" }
}

function Convert-FullAutoKeyPress($Event, $Aliases, [bool]$SingleKey = $false) {
  $key = [string]$Event.KeyCode
  $names = @{
    Enter='Return'; Back='Backspace'; Prior='PageUp'; Next='PageDown'; Snapshot='PrintScreen'; Capital='CapsLock'
    Scroll='ScrollLock'; ShiftKey='Shift'; ControlKey='Control'; Menu='Alt'; Add='NumpadPlus'
    Subtract='NumpadMinus'; Multiply='NumpadStar'; Divide='NumpadSlash'; Oemtilde='Backtick'
    Oem3='Backtick'; OemMinus='Minus'; Oemplus='Plus'; Oemcomma='Comma'; OemPeriod='Period'
    OemSemicolon='Semicolon'; Oem1='Semicolon'; OemQuestion='Slash'; Oem2='Slash'
    OemPipe='Backslash'; Oem5='Backslash'; OemOpenBrackets='LBracket'; Oem4='LBracket'
    OemCloseBrackets='RBracket'; Oem6='RBracket'; OemQuotes='Quote'; Oem7='Quote'
  }
  if ($names.ContainsKey($key)) { $key = $names[$key] }
  elseif ($key -match '^D([0-9])$') { $key = $Matches[1] }
  elseif ($key -match '^NumPad([0-9])$') { $key = "Numpad$($Matches[1])" }
  if ((Get-FullAutoKeyNames) -cnotcontains $key) { return }
  if ($SingleKey) { return $key }
  if ($key -eq 'Control' -and $Aliases -and $Aliases.PSObject.Properties['Ctrl']) {
    return [string]$Aliases.Ctrl
  }
  $prefix = ''
  if ($Event.Control -and $key -ne 'Control') { $prefix += 'Ctrl+' }
  if ($Event.Shift -and $key -ne 'Shift') { $prefix += 'Shift+' }
  if ($Event.Alt -and $key -ne 'Alt') { $prefix += 'Alt+' }
  $prefix + $key
}

function Get-FullAutoChoiceIndex($Setting, [hashtable]$Values) {
  for ($i = 0; $i -lt $Setting.choices.Count; $i++) {
    $match = $true
    foreach ($p in $Setting.choices[$i].set.PSObject.Properties) {
      if ($Values[$p.Name] -cne [string]$p.Value) { $match = $false; break }
    }
    if ($match) { return $i }
  }
  -1
}

function Set-FullAutoBindPicker($Picker, [string]$Key) {
  if (!$Key) { $Picker.SelectedIndex = 0; return }
  if (!$Picker.Items.Contains($Key)) { [void]$Picker.Items.Add($Key) }
  $Picker.SelectedItem = $Key
}

function Add-FullAutoLabel($Parent, [string]$Title, [int]$X, [int]$Y, [int]$Width, [int]$Height) {
  $label = New-Object Windows.Forms.Label
  $label.Text = $Title
  $label.SetBounds($X, $Y, $Width, $Height)
  $Parent.Controls.Add($label)
  $label
}

function New-FullAutoButton([string]$Title, [int]$Width) {
  $b = New-Object Windows.Forms.Button
  $b.Text = $Title
  $b.Size = New-Object Drawing.Size($Width, 32)
  $b
}

function New-FullAutoCombo([string]$Title, $Parent, [int]$X, [int]$Y, [int]$Width) {
  $box = New-Object Windows.Forms.ComboBox
  $box.DropDownStyle = 'DropDownList'
  $box.AccessibleName = $Title
  $box.SetBounds($X, $Y, $Width, 26)
  $Parent.Controls.Add($box)
  $box
}

function New-FullAutoRow($TabList, [int]$Height) {
  $row = New-Object Windows.Forms.Panel
  $row.Size = New-Object Drawing.Size(650, $Height)
  $TabList.Controls.Add($row)
  $row
}

function Set-FullAutoPanelValues([hashtable]$Values) {
  foreach ($row in $script:FullAutoRows) {
    if ($row.Kind -eq 'Choice') {
      $row.Control.SelectedIndex = Get-FullAutoChoiceIndex $row.Setting $Values
    } elseif ($row.Kind -eq 'Slider') {
      $row.Control.Value = [Math]::Min($row.Control.Maximum, [Math]::Max($row.Control.Minimum, [decimal]::Parse($Values[$row.Key], $script:Invariant)))
    } else {
      $items = @((ConvertFrom-FullAutoBinding $Values[$row.Key]) -split [regex]::Escape($row.Setting.bindings.separator))
      for ($j = 0; $j -lt $row.Pickers.Count; $j++) {
        Set-FullAutoBindPicker $row.Pickers[$j] $(if ($j -lt $items.Count) { $items[$j].Trim() })
      }
    }
  }
  Update-FullAutoVisibility
}

function Get-FullAutoPanelEdits {
  $changes = @{}
  foreach ($row in $script:FullAutoRows) {
    if ($row.Kind -eq 'Choice') {
      if ($row.Control.SelectedIndex -ge 0) {
        foreach ($p in $row.Setting.choices[$row.Control.SelectedIndex].set.PSObject.Properties) {
          $changes[$p.Name] = [string]$p.Value
        }
      }
    } elseif ($row.Kind -eq 'Slider') {
      $changes[$row.Key] = $row.Control.Value.ToString($script:Invariant)
    } else {
      $keys = @($row.Pickers | Where-Object { $_.SelectedIndex -gt 0 } | ForEach-Object { [string]$_.SelectedItem } | Select-Object -Unique)
      $changes[$row.Key] = ConvertTo-Json -InputObject ($keys -join $row.Setting.bindings.separator) -Compress
    }
  }
  $changes
}

function Update-FullAutoVisibility {
  foreach ($row in $script:FullAutoRows) {
    if (!$row.Setting.when) { continue }
    $enabled = $true
    foreach ($condition in $row.Setting.when.PSObject.Properties) {
      $actual = $script:FullAutoStart[$condition.Name]
      foreach ($choice in $script:FullAutoRows) {
        if ($choice.Kind -ne 'Choice' -or $choice.Control.SelectedIndex -lt 0) { continue }
        $p = $choice.Setting.choices[$choice.Control.SelectedIndex].set.PSObject.Properties[$condition.Name]
        if ($p) { $actual = [string]$p.Value; break }
      }
      if ($actual -cne [string]$condition.Value) { $enabled = $false; break }
    }
    $row.Panel.Enabled = $enabled
  }
}

function New-FullAutoSettingsWindow($Settings) {
  [Windows.Forms.Application]::EnableVisualStyles()
  $window = New-Object Windows.Forms.Form
  $window.Text = 'Full Auto Settings'
  $window.StartPosition = 'CenterScreen'
  $window.AutoScaleMode = 'Font'
  $window.Font = New-Object Drawing.Font('Segoe UI', 9)
  $window.Size = New-Object Drawing.Size(770, 650)
  $window.MinimumSize = New-Object Drawing.Size(754, 500)
  $window.MaximizeBox = $false
  $banner = New-Object Windows.Forms.Label
  $banner.Text = 'Standalone game settings. Close Full Auto before saving; changes apply the next time you play.'
  $banner.Padding = New-Object Windows.Forms.Padding(12, 12, 12, 0)
  $banner.Dock = 'Top'
  $banner.Height = 42
  $footer = New-Object Windows.Forms.FlowLayoutPanel
  $footer.Dock = 'Bottom'
  $footer.Height = 53
  $footer.Padding = New-Object Windows.Forms.Padding(8, 8, 8, 0)
  $footer.FlowDirection = 'RightToLeft'
  $save = New-FullAutoButton 'Save Settings' 120
  $cancel = New-FullAutoButton 'Cancel' 85
  $reset = New-FullAutoButton 'Restore Defaults' 130
  $cancel.DialogResult = 'Cancel'
  $window.CancelButton = $cancel
  $mods = New-FullAutoButton 'Open DLC/Mods Folder' 165
  $mods.add_Click({
    try {
      $folder = Get-FullAutoDlcModsPath
      [void][IO.Directory]::CreateDirectory($folder)
      Invoke-Item -LiteralPath $folder -ErrorAction Stop
    } catch {
      [void][Windows.Forms.MessageBox]::Show($_.Exception.Message, 'Could not open DLC/Mods folder', 'OK', 'Warning')
    }
  })
  $footer.Controls.AddRange(@($save, $cancel, $reset, $mods))
  $tabs = New-Object Windows.Forms.TabControl
  $tabs.Dock = 'Fill'
  $window.Controls.AddRange(@($tabs, $footer, $banner))
  $pages = @{}
  $script:FullAutoRows = New-Object 'System.Collections.Generic.List[object]'
  foreach ($s in $Settings) {
    if (!$pages.ContainsKey($s.group)) {
      $page = New-Object Windows.Forms.TabPage
      $page.Text = $s.group
      $flow = New-Object Windows.Forms.FlowLayoutPanel
      $flow.Dock = 'Fill'
      $flow.AutoScroll = $true
      $flow.FlowDirection = 'TopDown'
      $flow.WrapContents = $false
      $page.Controls.Add($flow)
      $tabs.TabPages.Add($page)
      $pages[$s.group] = $flow
    }
    $tab = $pages[$s.group]
    if ($s.bindings) {
      $header = New-FullAutoRow $tab 32
      $heading = Add-FullAutoLabel $header $s.label 10 8 260 20
      $heading.Font = New-Object Drawing.Font($window.Font, [Drawing.FontStyle]::Bold)
      if ($s -eq ($Settings | Where-Object bindings | Select-Object -First 1)) {
        $null = Add-FullAutoLabel $header 'Click a box and press a key, or choose from its menu.' 275 8 370 20
      }
      foreach ($action in $s.bindings.actions) {
        $row = New-FullAutoRow $tab 32
        $null = Add-FullAutoLabel $row $action.label 18 5 255 22
        $pickers = for ($i = 0; $i -lt $s.bindings.max; $i++) {
          $picker = New-FullAutoCombo "$($action.label), binding $($i + 1)" $row (275 + 121 * $i) 1 116
          [void]$picker.Items.Add('Unassigned')
          [void]$picker.Items.AddRange([object[]](Get-FullAutoKeyNames))
          $picker.Tag = @{ Aliases=$s.bindings.names; SingleKey=($action.key -eq 'full_auto/guide_key') }
          $picker.add_PreviewKeyDown({ param($sender,$event) if ($event.KeyCode -ne 'Tab' -and $event.KeyCode -ne 'F4') { $event.IsInputKey = $true } })
          $picker.add_KeyDown({
            param($sender,$event)
            if ($sender.DroppedDown -or $event.KeyCode -eq 'Tab' -or ($event.Alt -and $event.KeyCode -eq 'F4')) { return }
            $key = Convert-FullAutoKeyPress $event $sender.Tag.Aliases $sender.Tag.SingleKey
            if ($key) { Set-FullAutoBindPicker $sender $key; $event.SuppressKeyPress = $true }
          })
          $picker
        }
        $script:FullAutoRows.Add(@{ Kind='Binding'; Setting=$s; Key=$action.key; Pickers=@($pickers); Panel=$row })
      }
    } else {
      $row = New-FullAutoRow $tab 69
      $null = Add-FullAutoLabel $row $s.label 10 8 270 23
      if ($s.choices) {
        $control = New-FullAutoCombo $s.label $row 280 4 330
        [void]$control.Items.AddRange([object[]]@($s.choices | ForEach-Object { [string]$_.label }))
        $control.add_SelectedIndexChanged({ Update-FullAutoVisibility })
        $script:FullAutoRows.Add(@{ Kind='Choice'; Setting=$s; Control=$control; Panel=$row })
      } else {
        $control = New-Object Windows.Forms.NumericUpDown
        $control.AccessibleName = $s.label
        $control.Maximum = [decimal]$s.slider.max
        $control.Minimum = [decimal]$s.slider.min
        $control.Increment = [decimal]$s.slider.step
        $control.SetBounds(280, 5, 135, 26)
        $row.Controls.Add($control)
        $script:FullAutoRows.Add(@{ Kind='Slider'; Setting=$s; Key=$s.slider.key; Control=$control; Panel=$row })
      }
      $help = Add-FullAutoLabel $row $s.help 10 34 631 34
      $help.ForeColor = [Drawing.SystemColors]::GrayText
    }
  }
  $reset.add_Click({ Set-FullAutoPanelValues $script:FullAutoDefaults })
  $save.add_Click({
    try {
      $changes = Get-FullAutoPanelEdits
      $out = Merge-FullAutoProfile $script:FullAutoOriginal $changes
      Save-FullAutoProfile $script:FullAutoPath $script:FullAutoExpected $out
      [void][Windows.Forms.MessageBox]::Show('Settings saved. Start Full Auto to use them.', 'Full Auto Settings', 'OK', 'Information')
      $script:FullAutoWindow.DialogResult = 'OK'
      $script:FullAutoWindow.Close()
    } catch {
      [void][Windows.Forms.MessageBox]::Show($_.Exception.Message, 'Could not save Full Auto settings', 'OK', 'Warning')
    }
  })
  $window
}

if ($FunctionsOnly) { return }

. (Join-Path $PSScriptRoot 'standalone-install.ps1')
$baseBuild = Join-Path (Split-Path -Parent $PSScriptRoot) 'standalone-build.ps1'
$versionLine = Select-String -LiteralPath $baseBuild -Pattern '^\$baseVersion\s*=\s*\[version\]\x27([0-9.]+)\x27$'
if ($versionLine) {
  $profileRoot = Split-Path -Parent (Get-FullAutoProfilePath)
  $betaLine = @(Select-String -LiteralPath $baseBuild -Pattern '^\$followBeta\s*=\s*\$true\s*$')
  $installed = Get-FullAutoReadyUpdate -Root (Join-Path $profileRoot 'updates') -BaseVersion ([version]$versionLine.Matches[0].Groups[1].Value) -BaseIsBeta:($betaLine.Count -eq 1)
  if ($installed) {
    $manifest = Join-Path $installed.Bundle 'recomplauncher.json'
    if (Test-Path -LiteralPath $manifest -PathType Leaf) { $script:FullAutoManifest = $manifest }
  }
}

try {
  Add-Type -AssemblyName System.Windows.Forms,System.Drawing
  $settings = @(Get-FullAutoDefinitions)
  $script:FullAutoPath = Get-FullAutoProfilePath
  $script:FullAutoExpected = if ([IO.File]::Exists($script:FullAutoPath)) { [IO.File]::ReadAllText($script:FullAutoPath, $script:Utf8) } else { '' }
  $script:FullAutoOriginal = [string]$script:FullAutoExpected
  $script:FullAutoDefaults = @{}
  foreach ($setting in $settings) { foreach ($kv in (Convert-FullAutoDefaults $setting).GetEnumerator()) { $script:FullAutoDefaults[$kv.Key] = $kv.Value } }
  $script:FullAutoStart = @{} + $script:FullAutoDefaults
  foreach ($kv in (Read-FullAutoProfile $script:FullAutoOriginal $script:FullAutoDefaults).GetEnumerator()) { $script:FullAutoStart[$kv.Key] = $kv.Value }
  $script:FullAutoWindow = New-FullAutoSettingsWindow $settings
  try {
    Set-FullAutoPanelValues $script:FullAutoStart
    [void]$script:FullAutoWindow.ShowDialog()
  } finally { $script:FullAutoWindow.Dispose() }
} catch {
  [Console]::Error.WriteLine($_.Exception.Message)
  exit 1
}
