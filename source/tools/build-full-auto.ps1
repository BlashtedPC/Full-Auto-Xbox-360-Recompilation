param(
    [Parameter(Mandatory)][string]$BuildRoot,
    [switch]$AcceptVsLicense,
    [switch]$PromptForBuildTools
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'full-auto-build-preflight.ps1')
$root = (Resolve-Path -LiteralPath $BuildRoot).Path
$bundle = Split-Path -Parent $PSScriptRoot
$sdk = Join-Path $PSScriptRoot 'sdk'
$source = Join-Path $root 'port'
$build = Join-Path $root 'build'
$rexglue = Join-Path $sdk 'bin/rexglue.exe'
$priorLogRoot = [Environment]::GetEnvironmentVariable('REX_APP_LOG_ROOT', 'Process')

try {
    . (Join-Path $PSScriptRoot 'windows-build-tools.ps1')
    Write-Output 'progress 0.55 Checking Windows build tools'
    if ($PromptForBuildTools -and !$AcceptVsLicense) {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
        $toolchain = Find-RecompBuildTools $vswhere
        if (!$toolchain) {
            Add-Type -AssemblyName System.Windows.Forms
            $choice = [Windows.Forms.MessageBox]::Show(
                "Full Auto needs Microsoft Visual Studio Build Tools to compile locally.`r`n`r`nMicrosoft license terms: https://visualstudio.microsoft.com/license-terms/`r`n`r`nChoose Yes to accept the terms and install the missing tools.",
                'Install Microsoft build tools?', 'YesNo', 'Question')
            $AcceptVsLicense = $choice -eq 'Yes'
        }
    }
    if (!$toolchain) { $toolchain = Get-RecompBuildTools -AcceptVsLicense:$AcceptVsLicense }
    Write-Output 'progress 0.56 Verifying Full Auto source and SDK files'
    Assert-FullAutoSourceInventory (Join-Path $PSScriptRoot 'host-abi.json')
    Write-Output 'progress 0.57 Testing local CMake/Ninja and MSVC runtime compatibility'
    $plan = Get-FullAutoCurrentBuildPlan
    Assert-FullAutoWindowsBuildPreflight $toolchain $root

    New-Item -ItemType Directory -Path $source -Force | Out-Null
    Get-ChildItem -LiteralPath (Join-Path $bundle 'port') -Force | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $source -Recurse -Force
    }
    $manifest = Join-Path $source 'full_auto_manifest.toml'
    if (!(Test-Path -LiteralPath $manifest)) { throw 'Full Auto SDK 0.16 project manifest is missing.' }

    Write-Output 'progress 0.60 Applying Title Update 1 and translating the verified game'
    $diagnostics = (New-Item -ItemType Directory -Path (Join-Path $root 'build-diagnostics/codegen') -Force).FullName
    # Keep codegen diagnostics in the install's build workspace, including
    # the SDK generation check run by CMake under this same process scope.
    [Environment]::SetEnvironmentVariable('REX_APP_LOG_ROOT', $diagnostics, 'Process')
    Invoke-FullAutoLoggedBuild $rexglue @('codegen',(Join-Path $source 'full_auto_manifest.toml')) (Join-Path $diagnostics 'codegen.log') 'ReXGlue code generation'
    if (!(Test-Path -LiteralPath (Join-Path $source 'generated/default/sources.cmake'))) {
        throw 'ReXGlue could not translate the updated Full Auto executable.'
    }

    Write-Output 'progress 0.75 Compiling Full Auto locally'
    $configure = @('-S', $source, '-B', $build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
        "-DCMAKE_MAKE_PROGRAM=$($toolchain.Ninja.Replace('\','/'))",
        "-DCMAKE_RC_COMPILER=$($toolchain.Rc.Replace('\','/'))",
        "-DCMAKE_C_COMPILER=$($toolchain.Clang.Replace('\','/'))",
        "-DCMAKE_CXX_COMPILER=$($toolchain.ClangXX.Replace('\','/'))",
        "-DCMAKE_PREFIX_PATH=$($sdk.Replace('\','/'))",
        "-Drexglue_DIR=$($sdk.Replace('\','/'))/lib/cmake/rexglue",
        "-DSDL3_DIR=$($sdk.Replace('\','/'))/cmake",
        '-DCMAKE_CXX_COMPILER_TARGET=x86_64-pc-windows-msvc',
        '-DCMAKE_C_COMPILER_TARGET=x86_64-pc-windows-msvc',
        '-DCMAKE_FIND_USE_PACKAGE_REGISTRY=FALSE',
        '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=FALSE',
        '-DRL_ACH_RETROACHIEVEMENTS=OFF',
        "-DFULL_AUTO_SETTINGS_MANIFEST=$((Join-Path $bundle 'recomplauncher.json').Replace('\','/'))",
        "-DREXLIVELESS_SOURCE=$($source.Replace('\','/'))/thirdparty/rexliveless",
        "-DRECOMP_ACHIEVEMENTS_SOURCE=$($source.Replace('\','/'))/thirdparty/recomp_achievements")
    Invoke-FullAutoLoggedBuild $toolchain.CMake $configure (Join-Path $diagnostics 'cmake-configure.log') 'CMake configuration'
    # Give Ninja ownership of the codegen dependencies before applying any
    # project callbacks. Never edit guest inputs or distribute generated code.
    Invoke-FullAutoLoggedBuild $toolchain.CMake @('--build',$build,'--target','full_auto_codegen','--parallel','1') (Join-Path $diagnostics 'cmake-codegen.log') 'pinned code generation'
    $hookArgs = @{
        GeneratedRoot = Join-Path $source 'generated/default'
        Plan = Join-Path $PSScriptRoot 'full-auto-016-hooks.json'
    }
    $hookStage = Join-Path $PSScriptRoot 'Stage-FullAuto016Hooks.ps1'
    & $hookStage @hookArgs

    # Re-measure after configure/codegen and again before host build.
    # Translated files need less memory each, so they get more workers.
    # Never run the lanes concurrently.
    $plan = Get-FullAutoCurrentBuildPlan
    if ($plan.Generated -gt $plan.Host) {
        Write-Output "Using $($plan.Generated) workers for generated files before the host build."
        Invoke-FullAutoLoggedBuild $toolchain.CMake @('--build',$build,'--target','full_auto_recompiled','--parallel',[string]$plan.Generated) (Join-Path $diagnostics 'generated-fast-lane.log') 'generated compile'
    }
    $plan = Get-FullAutoCurrentBuildPlan
    Write-Output "Using $($plan.Host) local compile worker(s) based on available RAM and commit."
    Invoke-FullAutoLoggedBuild $toolchain.CMake @('--build',$build,'--target','full_auto','--parallel',[string]$plan.Host) (Join-Path $diagnostics 'ninja-build.log') 'local Ninja compile/link'
    & $hookStage @hookArgs -VerifyOnly


    $bin = (New-Item -ItemType Directory -Path (Join-Path $root 'bin') -Force).FullName
    Copy-Item -LiteralPath (Join-Path $build 'full_auto.exe') -Destination $bin
    Get-ChildItem -LiteralPath $build -Filter '*.dll' -File | Copy-Item -Destination $bin
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'vr') -Destination $bin -Recurse -Force
    # Pipeline descriptions compiled ahead of the first race (hashes and states only).
    Copy-Item -LiteralPath (Join-Path $source 'prewarm') -Destination $bin -Recurse -Force
    . (Join-Path $PSScriptRoot 'Install-FullAutoDiscordRuntime.ps1')
    [void](Install-FullAutoDiscordRuntime -RuntimeRoot (Join-Path $PSScriptRoot 'discord-runtime') -DestinationBin $bin)
    Write-Output 'progress 0.95 The local Full Auto build is ready'
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    exit 1
} finally {
    [Environment]::SetEnvironmentVariable('REX_APP_LOG_ROOT', $priorLogRoot, 'Process')
}
