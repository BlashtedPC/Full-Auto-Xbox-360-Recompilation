# Shared Windows toolchain discovery and optional installation for local recomp builds.

function Find-RecompTool([string]$Name, [string[]]$Locations, [version]$MinimumVersion) {
  $paths = $Locations + @(Get-Command $Name -CommandType Application -All -ErrorAction SilentlyContinue |
    Select-Object -ExpandProperty Source)
  foreach ($tool in $paths | Select-Object -Unique) {
    if (!$tool -or !(Test-Path -LiteralPath $tool -PathType Leaf)) { continue }
    $banner = @(& $tool --version)
    if ($LASTEXITCODE -eq 0 -and $banner[0] -match '(\d+\.\d+(\.\d+)?)' -and
        [version]$Matches[1] -ge $MinimumVersion) {
      return $tool
    }
  }
}

function Find-RecompBuildTools([string]$VsWhere) {
  if (!(Test-Path -LiteralPath $VsWhere -PathType Leaf)) { return }
  $instances = & $VsWhere -products '*' -version '[17.0,)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  foreach ($vs in $instances) {
    $cmakeRoot = "$vs/Common7/IDE/CommonExtensions/Microsoft/CMake"
    $cmake = Find-RecompTool 'cmake.exe' @("$cmakeRoot/CMake/bin/cmake.exe") '3.25'
    $ninja = Find-RecompTool 'ninja.exe' @("$cmakeRoot/Ninja/ninja.exe") '1.10'
    $cxx = Find-RecompTool 'clang++.exe' @(
      "$vs/VC/Tools/Llvm/x64/bin/clang++.exe",
      "$vs/VC/Tools/Llvm/bin/clang++.exe",
      "$env:ProgramFiles/LLVM/bin/clang++.exe"
    ) '18.0'
    if (!$cmake -or !$ninja -or !$cxx) { continue }
    $cc = Join-Path (Split-Path -Parent $cxx) 'clang.exe'
    if (!(Test-Path -LiteralPath $cc -PathType Leaf)) { continue }

    $shell = "$vs/Common7/Tools/Microsoft.VisualStudio.DevShell.dll"
    if (!(Test-Path -LiteralPath $shell -PathType Leaf)) { continue }
    $originalEnv = [Environment]::GetEnvironmentVariables('Process')
    $usable = $false
    try {
      Import-Module -Name $shell -Force
      Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' |
        Out-Host
      if (!$env:WindowsSdkDir -or !$env:WindowsSDKVersion -or !$env:VCToolsInstallDir) { continue }

      $sdkVersion = $env:WindowsSDKVersion.TrimEnd('\', '/')
      $rc = Join-Path $env:WindowsSdkDir "bin/$sdkVersion/x64/rc.exe"
      $sdkLibs = Join-Path $env:WindowsSdkDir "Lib/$sdkVersion"
      $linker = Join-Path $env:VCToolsInstallDir 'bin/Hostx64/x64/link.exe'
      $available = Test-Path -LiteralPath $rc,"$sdkLibs/um/x64/kernel32.lib","$sdkLibs/ucrt/x64/ucrt.lib",$linker -PathType Leaf
      if ($available -notcontains $false) {
        $usable = $true
        return @{ CMake = $cmake; Ninja = $ninja; Clang = $cc; ClangXX = $cxx; Rc = $rc }
      }
    } catch {
      [Console]::Error.WriteLine("Could not initialize the Visual Studio tools at $vs. $($_.Exception.Message)")
    } finally {
      if (!$usable) {
        foreach ($name in [Environment]::GetEnvironmentVariables('Process').Keys) {
          if (!$originalEnv.Contains($name)) { [Environment]::SetEnvironmentVariable($name, $null, 'Process') }
        }
        foreach ($name in $originalEnv.Keys) {
          [Environment]::SetEnvironmentVariable($name, $originalEnv[$name], 'Process')
        }
      }
    }
  }
}

function Get-RecompManualToolInstructions {
  'Install the missing tools manually and run Easy Setup again. Get Microsoft Visual Studio Build Tools at https://visualstudio.microsoft.com/downloads/#build-tools-for-visual-studio. In the Visual Studio Installer, select Desktop development with C++, MSVC x64/x86 tools, a Windows SDK, C++ CMake tools for Windows (includes Ninja), and C++ Clang Compiler for Windows.'
}

function Install-RecompBuildTools([string]$VsWhere) {
  $folder = Join-Path ([IO.Path]::GetTempPath()) ("recomp-build-tools-" + [guid]::NewGuid())
  $installer = Join-Path $folder 'vs_BuildTools.exe'
  try {
    New-Item -Path $folder -ItemType Directory | Out-Null
    [Console]::WriteLine('progress 0.28 Downloading Microsoft Visual Studio Build Tools')
    $download = @{
      Uri = 'https://aka.ms/vs/17/release/vs_BuildTools.exe'
      UseBasicParsing = $true
      OutFile = $installer
      TimeoutSec = 90
    }
    Invoke-WebRequest @download
    $signature = Get-AuthenticodeSignature -LiteralPath $installer
    if ($signature.Status -ne 'Valid' -or
        $signature.SignerCertificate.GetNameInfo([Security.Cryptography.X509Certificates.X509NameType]::SimpleName, $false) -ne 'Microsoft Corporation') {
      throw 'The downloaded installer does not have a valid Microsoft signature.'
    }

    $arguments = @('--wait', '--passive', '--norestart',
      '--add', 'Microsoft.VisualStudio.Workload.VCTools',
      '--add', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
      '--add', 'Microsoft.VisualStudio.Component.Windows11SDK.26100',
      '--add', 'Microsoft.VisualStudio.Component.VC.CMake.Project',
      '--add', 'Microsoft.VisualStudio.Component.VC.Llvm.Clang')
    if (Test-Path -LiteralPath $VsWhere -PathType Leaf) {
      $existing = & $VsWhere -latest -products Microsoft.VisualStudio.Product.BuildTools -version '[17.0,18.0)' -property installationPath
      if ($existing) { $arguments = @('modify', '--installPath', ('"{0}"' -f $existing)) + $arguments }
    }

    [Console]::WriteLine('progress 0.30 Installing build tools. Approve the Windows administrator prompt if it appears.')
    $process = Start-Process -FilePath $installer -ArgumentList $arguments -Verb RunAs -Wait -PassThru
    if ($process.ExitCode -notin 0,1641,3010) {
      throw "Microsoft Build Tools returned exit code $($process.ExitCode)."
    }
  } catch {
    throw "Automatic build tool setup could not finish. $($_.Exception.Message) $(Get-RecompManualToolInstructions)"
  } finally {
    if (Test-Path -LiteralPath $installer -PathType Leaf) {
      Remove-Item -LiteralPath $installer -ErrorAction SilentlyContinue
    }
    if ((Test-Path -LiteralPath $folder -PathType Container) -and
        !(Get-ChildItem -LiteralPath $folder -Force | Select-Object -First 1)) {
      Remove-Item -LiteralPath $folder -ErrorAction SilentlyContinue
    }
  }
  if ($process.ExitCode -in 1641,3010) {
    throw 'Microsoft Build Tools requires a Windows restart. Restart and run Easy Setup again.'
  }
}

function Get-RecompBuildTools([switch]$AcceptVsLicense) {
  $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
  $tools = Find-RecompBuildTools $vswhere
  if ($tools) { return $tools }
  if (!$AcceptVsLicense) {
    throw "Compatible build tools are missing. To download them, enable Install missing Microsoft Visual Studio Build Tools in Easy Setup. $(Get-RecompManualToolInstructions)"
  }

  Install-RecompBuildTools $vswhere
  $tools = Find-RecompBuildTools $vswhere
  if (!$tools) {
    throw "The installer finished, but setup still cannot find all required tools. $(Get-RecompManualToolInstructions)"
  }
  return $tools
}
