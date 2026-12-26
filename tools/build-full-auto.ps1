param(
    [Parameter(Mandatory)][string]$BuildRoot,
    [switch]$AcceptVsLicense,
    [switch]$PromptForBuildTools
)

$ErrorActionPreference = 'Stop'
$env:PSModulePath = "$PSHOME/Modules;$env:PSModulePath"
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
    . (Join-Path $PSScriptRoot 'full-auto-build-preflight.ps1')
    Write-Output 'progress 0.56 Verifying Full Auto source and SDK files'
    Assert-FullAutoSourceInventory (Join-Path $PSScriptRoot 'host-abi.json')
    Write-Output 'progress 0.57 Testing local CMake/Ninja and MSVC runtime compatibility'
    Assert-FullAutoWindowsBuildPreflight $toolchain $root

    New-Item -ItemType Directory -Path $source -Force | Out-Null
    Get-ChildItem -LiteralPath (Join-Path $bundle 'port') -Force | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $source -Recurse -Force
    }
    $manifest = Join-Path $source 'full_auto_manifest.toml'
    if (!(Test-Path -LiteralPath $manifest)) { throw 'Full Auto SDK 0.15 project manifest is missing.' }

    Write-Output 'progress 0.60 Applying Title Update 1 and translating the verified game'
    $diagnostics = (New-Item -ItemType Directory -Path (Join-Path $root 'build-diagnostics/codegen') -Force).FullName
    # Keep codegen diagnostics in the install's build workspace, including
    # the SDK generation check run by CMake under this same process scope.
    [Environment]::SetEnvironmentVariable('REX_APP_LOG_ROOT', $diagnostics, 'Process')
    & $rexglue codegen (Join-Path $source 'full_auto_manifest.toml')
    $codegenExit = $LASTEXITCODE
    if ($codegenExit -ne 0 -or !(Test-Path -LiteralPath (Join-Path $source 'generated/default/sources.cmake'))) {
        throw 'ReXGlue could not translate the updated Full Auto executable.'
    }

    Write-Output 'progress 0.75 Compiling Full Auto locally'
    $configure = @('-S', $source, '-B', $build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
        "-DCMAKE_MAKE_PROGRAM=$($toolchain.Ninja.Replace('\','/'))",
        "-DCMAKE_RC_COMPILER=$($toolchain.Rc.Replace('\','/'))",
        "-DCMAKE_C_COMPILER=$($toolchain.Clang.Replace('\','/'))",
        "-DCMAKE_CXX_COMPILER=$($toolchain.ClangXX.Replace('\','/'))",
        "-DCMAKE_PREFIX_PATH=$($sdk.Replace('\','/'))",
        "-DFULL_AUTO_SETTINGS_MANIFEST=$((Join-Path $bundle 'recomplauncher.json').Replace('\','/'))",
        "-DREXLIVELESS_SOURCE=$($source.Replace('\','/'))/thirdparty/rexliveless",
        "-DRECOMP_ACHIEVEMENTS_SOURCE=$($source.Replace('\','/'))/thirdparty/recomp_achievements")
    & $toolchain.CMake @configure
    if ($LASTEXITCODE -ne 0) { throw 'CMake could not configure the Full Auto build.' }
    # Give Ninja ownership of the codegen dependencies before applying any
    # project callbacks. Never edit guest inputs or distribute generated code.
    & $toolchain.CMake --build $build --target full_auto_codegen --parallel 3
    if ($LASTEXITCODE -ne 0) { throw 'The pinned Full Auto code generation failed.' }
    $hookArgs = @{
        GeneratedRoot = Join-Path $source 'generated/default'
        Plan = Join-Path $PSScriptRoot 'full-auto-015-hooks.json'
    }
    $hookStage = Join-Path $PSScriptRoot 'Stage-FullAuto015Hooks.ps1'
    & $hookStage @hookArgs

    # Available commit can be much lower than free physical RAM. Do not
    # start eight Clang jobs on a system that cannot commit their memory.
    $cpuLimit = [Math]::Min(12, [Environment]::ProcessorCount)
    $compileJobs = [Math]::Min(2, $cpuLimit)
    $headroom = $null
    try {
        $memory = Get-CimInstance -ClassName Win32_OperatingSystem -Property FreePhysicalMemory,FreeVirtualMemory -OperationTimeoutSec 3 -ErrorAction Stop
        if ($memory.FreePhysicalMemory -gt 0 -and $memory.FreeVirtualMemory -gt 0) {
            $headroom = [Math]::Min([double]$memory.FreePhysicalMemory, [double]$memory.FreeVirtualMemory) * 1KB
        }
    } catch {
        # CIM can be unavailable under restricted or noninteractive setup.
    }
    if ($null -eq $headroom) {
        try {
            if (-not ('FullAuto.Build.MemoryProbe' -as [type])) {
                Add-Type -ErrorAction Stop -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
namespace FullAuto.Build {
    public static class MemoryProbe {
        [StructLayout(LayoutKind.Sequential)]
        private struct Info {
            public uint Size;
            public UIntPtr CommitTotal, CommitLimit, CommitPeak, PhysicalTotal, PhysicalAvailable;
            public UIntPtr SystemCache, KernelTotal, KernelPaged, KernelNonpaged, PageSize;
            public uint HandleCount, ProcessCount, ThreadCount;
        }
        [DllImport("psapi.dll", ExactSpelling = true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        private static extern bool GetPerformanceInfo(ref Info info, uint size);

        public static double AvailableBytes() {
            Info info = new Info();
            info.Size = (uint)Marshal.SizeOf(typeof(Info));
            if (!GetPerformanceInfo(ref info, info.Size)) return 0;
            ulong total = info.CommitTotal.ToUInt64(), limit = info.CommitLimit.ToUInt64();
            ulong available = info.PhysicalAvailable.ToUInt64(), page = info.PageSize.ToUInt64();
            if (page == 0 || available == 0 || available > info.PhysicalTotal.ToUInt64() ||
                total == 0 || limit <= total) return 0;
            return (double)Math.Min(available, limit - total) * page;
        }
    }
}
'@
            }
            $nativeHeadroom = [FullAuto.Build.MemoryProbe]::AvailableBytes()
            if ($nativeHeadroom -gt 0) { $headroom = $nativeHeadroom }
        } catch {
            # Keep the conservative default if both probes are unavailable.
        }
    }
    if ($headroom -gt 0) {
        # Reserve 1 GiB for the desktop and budget 1.5 GiB per compiler.
        $memoryJobs = [int][Math]::Max(1, [Math]::Floor(($headroom - 1GB) / (1536 * 1MB)))
        $compileJobs = [Math]::Min($cpuLimit, $memoryJobs)
    }
    # Experimental fast lane: run only the existing generated target before
    # the host/Guide objects. Do not increase the host worker budget.
    # Keep the whole attempt private until it passes a clean installer build.
    $generatedJobs = 1
    if ($null -ne $headroom -and $headroom -ge 2560MB) {
        $generatedJobs = [Math]::Min([Math]::Min($cpuLimit, 3), [int][Math]::Max(1, [Math]::Floor(($headroom - 1280MB) / 448MB)))
    }
    if ($generatedJobs -gt $compileJobs) {
        Write-Output "Using $generatedJobs workers for generated files and $compileJobs for the host build."
        $generatedLog = Join-Path $diagnostics 'generated-fast-lane.log'
        $previousPreference = $ErrorActionPreference
        try {
            $ErrorActionPreference = 'Continue'
            & $toolchain.CMake --build $build --target full_auto_recompiled --parallel $generatedJobs 2>&1 | Tee-Object -FilePath $generatedLog | Out-Host
            $generatedExit = $LASTEXITCODE
        } finally {
            $ErrorActionPreference = $previousPreference
        }
        if ($generatedExit -ne 0) {
            if (!(Select-String -LiteralPath $generatedLog -Pattern 'LLVM ERROR: out of memory|Allocation failed' -Quiet)) {
                throw 'The generated compile failed for a reason other than the known memory limit.'
            }
            Write-Warning 'Generated prebuild ran low on memory. Retrying unfinished objects with one compiler.'
            & $toolchain.CMake --build $build --target full_auto_recompiled --parallel 1
            if ($LASTEXITCODE -ne 0) { throw 'The one-worker retry did not finish.' }
        }
    }

    Write-Output "Using $compileJobs local compile worker(s) based on available memory."
    & $toolchain.CMake --build $build --target full_auto --parallel $compileJobs
    if ($LASTEXITCODE -ne 0) { throw 'The local Full Auto compile failed.' }
    & $hookStage @hookArgs -VerifyOnly


    $bin = (New-Item -ItemType Directory -Path (Join-Path $root 'bin') -Force).FullName
    Copy-Item -LiteralPath (Join-Path $build 'full_auto.exe') -Destination $bin
    Get-ChildItem -LiteralPath $build -Filter '*.dll' -File | Copy-Item -Destination $bin
    Write-Output 'progress 0.95 The local Full Auto build is ready'
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    exit 1
} finally {
    [Environment]::SetEnvironmentVariable('REX_APP_LOG_ROOT', $priorLogRoot, 'Process')
}
