# Native Windows PowerShell module must win even when launched from a pwsh parent.
$faSystemModules=Join-Path $PSHOME 'Modules'
$faOtherModules=@($env:PSModulePath -split [IO.Path]::PathSeparator | Where-Object { $_ -and $_ -ne $faSystemModules })
$env:PSModulePath=(@($faSystemModules)+$faOtherModules) -join [IO.Path]::PathSeparator
Import-Module (Join-Path $faSystemModules 'Microsoft.PowerShell.Utility/Microsoft.PowerShell.Utility.psd1') -ErrorAction Stop


# Testable scheduler: min(free physical, available commit); explicit override
# only lowers CPU ceiling. Unknown memory runs one compiler. Known insufficient
# memory fails before expensive work, preserving at least 4 GiB / 20% headroom.
function Get-FullAutoBuildPlan([int]$CpuCount,[double]$HeadroomBytes=-1.0,[string]$Override=$env:FULL_AUTO_MAX_BUILD_JOBS) {
    $cpu=[Math]::Max(1,[Math]::Min(24,$CpuCount))
    $maxJobs=0
    if ([int]::TryParse($Override,[ref]$maxJobs) -and $maxJobs -gt 0) { $cpu=[Math]::Min($cpu,$maxJobs) }
    if ($HeadroomBytes -lt 0 -or [double]::IsNaN($HeadroomBytes) -or [double]::IsInfinity($HeadroomBytes)) {
        return [pscustomobject]@{ Host=1; Generated=1; ReserveBytes=4GB; Known=$false; CanBuild=$true }
    }
    $reserve=[Math]::Max([double]4GB,$HeadroomBytes*0.20)
    $budget=[Math]::Max([double]0,$HeadroomBytes-$reserve)
    # Measured peaks: 0.25 GB for a translated file, 0.6 GB for a port file, 1 GB for the Guide.
    $canBuild=$budget -ge 2GB
    $hostJobs=if ($canBuild) { [int][Math]::Min([double]$cpu,[Math]::Floor($budget/768MB)) } else { 0 }
    $generatedJobs=[int][Math]::Min([double]$cpu,[Math]::Floor($budget/384MB))
    return [pscustomobject]@{ Host=$hostJobs; Generated=$generatedJobs; ReserveBytes=$reserve; Known=$true; CanBuild=$canBuild }
}
function Get-FullAutoMemoryHeadroom {
    try {
        $memory=Get-CimInstance -ClassName Win32_OperatingSystem -Property FreePhysicalMemory,FreeVirtualMemory -OperationTimeoutSec 3 -ErrorAction Stop
        if ($null -ne $memory.FreePhysicalMemory -and $null -ne $memory.FreeVirtualMemory -and
            $memory.FreePhysicalMemory -ge 0 -and $memory.FreeVirtualMemory -ge 0) {
            return [Math]::Min([double]$memory.FreePhysicalMemory,[double]$memory.FreeVirtualMemory)*1KB
        }
    } catch {}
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
            if (!GetPerformanceInfo(ref info, info.Size)) return -1;
            ulong total = info.CommitTotal.ToUInt64(), limit = info.CommitLimit.ToUInt64();
            ulong available = info.PhysicalAvailable.ToUInt64(), page = info.PageSize.ToUInt64();
            if (page == 0 || available > info.PhysicalTotal.ToUInt64() || limit == 0 || total > limit) return -1;
            return (double)Math.Min(available, limit - total) * page;
        }
    }
}
'@
        }
        return [FullAuto.Build.MemoryProbe]::AvailableBytes()
    } catch { return -1 }
}
function Get-FullAutoCurrentBuildPlan {
    $plan=Get-FullAutoBuildPlan ([Environment]::ProcessorCount) (Get-FullAutoMemoryHeadroom)
    if (!$plan.CanBuild) { throw 'Not enough available RAM/commit to compile Full Auto safely. Close other apps or increase the Windows paging file, then run setup again. Your original files and existing installation are unchanged.' }
    return $plan
}
function Invoke-FullAutoLoggedBuild([string]$Tool,[string[]]$Arguments,[string]$Log,[string]$Stage) {
    $oldPreference=$ErrorActionPreference
    try {
        $ErrorActionPreference='Continue'
        & $Tool @Arguments 2>&1 | Tee-Object -FilePath $Log | Out-Host
        $code=$LASTEXITCODE
    } finally { $ErrorActionPreference=$oldPreference }
    if ($code -ne 0) {
        # No automatic retry of ABI/Code6, Ninja, linker, cancellation, disk,
        # generic compiler failures or explicit OOM. Preserve original diagnostic.
        $detail=@(Select-String -LiteralPath $Log -Pattern '(?i)undefined symbol|(?:fatal )?error[: ]|LNK[0-9]+|ninja: build stopped|out of memory|Allocation failed|disk full|no space left' | Select-Object -First 5 | ForEach-Object {$_.Line})
        throw "Full Auto $Stage failed (exit $code). $($detail -join '; ') Details: $Log"
    }
}

# Test the exact current Windows compiler, SDK, linker, Ninja and runtime before
# the title's expensive build. Only synthetic input is compiled or run.
function Invoke-FullAutoProbeStep([string]$Tool, [string[]]$Arguments, [string]$Log, [string]$Stage) {
    $prior = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        $output = @(& $Tool @Arguments 2>&1 | ForEach-Object { $_.ToString() })
        $code = $LASTEXITCODE
    } finally { $ErrorActionPreference = $prior }
    Add-Content -LiteralPath $Log -Value @("$Stage exit: $code")
    if ($output.Count) { Add-Content -LiteralPath $Log -Value $output }
    if ($code -ne 0) {
        $detail = @($output | Where-Object { $_ -match '(?i)undefined symbol|(?:fatal )?error[: ]|LNK[0-9]+|ninja: build stopped' } | Select-Object -First 5)
        if (!$detail) { $detail = @($output | Select-Object -Last 5) }
        throw "Full Auto $Stage toolchain preflight failed. Update Visual Studio C++ Build Tools, its Windows SDK and LLVM/Clang; then retry. $($detail -join '; ') Details: $Log"
    }
}

function Assert-FullAutoWindowsBuildPreflight($Tools, [string]$BuildRoot) {
    $trial = Join-Path $BuildRoot ('abi-' + [guid]::NewGuid().ToString('N').Substring(0,8))
    New-Item -ItemType Directory -Path $trial -Force | Out-Null
    $log = Join-Path $trial 'probe.log'
    @("Compiler: $($Tools.ClangXX)","CMake: $($Tools.CMake)","Ninja: $($Tools.Ninja)","MSVC toolset: $env:VCToolsInstallDir","Windows SDK: $env:WindowsSDKVersion") | Set-Content -LiteralPath $log -Encoding UTF8
    @'
#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>
// The shipped rexxenos.lib references this symbol, even on a PC with older STL headers.
extern "C" std::uint32_t __stdcall __std_max_4u(const void*, const void*) noexcept;
int main(int argc, char**) {
    std::uint64_t values[] = {1, 1, static_cast<std::uint64_t>(argc + 1)};
    std::vector<std::shared_ptr<int>> sorted{std::make_shared<int>(2),std::make_shared<int>(1)};
    std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a,const auto& b){ return *a < *b; });
    const std::uint32_t numbers[] = {4,static_cast<std::uint32_t>(argc + 9),3};
    return (std::unique(values,values+3)-values)==2 && *sorted.front()==1 &&
           __std_max_4u(numbers,numbers+3)==static_cast<std::uint32_t>(argc+9) ? 0 : 1;
}
'@ | Set-Content -LiteralPath (Join-Path $trial 'probe.cpp') -Encoding ASCII
    # Avoid CMake's nested try_compile directories at long installation paths.
    # The real game CMake configure still runs after this synthetic Ninja probe.
    $clang = $Tools.ClangXX.Replace('\','/').Replace('$','$$')
    [IO.File]::WriteAllLines((Join-Path $trial 'build.ninja'), [string[]]@('rule compile_probe', ('  command = "{0}" --target=x86_64-pc-windows-msvc -std=c++23 -O2 -DNDEBUG -fms-runtime-lib=dll -fuse-ld=lld-link probe.cpp -o probe.exe' -f $clang), 'build probe.exe: compile_probe probe.cpp', 'default probe.exe'), [Text.UTF8Encoding]::new($false))
    Invoke-FullAutoProbeStep $Tools.CMake @('--version') $log 'CMake version check'
    Invoke-FullAutoProbeStep $Tools.Ninja @('-C',$trial,'-j','1') $log 'Ninja compile/link'
    $build = $trial
    $exe = Join-Path $build 'probe.exe'
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Full Auto toolchain preflight did not produce the synthetic probe. Details: $log" }
    try { $proc = Start-Process -FilePath $exe -WorkingDirectory $build -WindowStyle Hidden -Wait -PassThru; $runtime = $proc.ExitCode }
    catch { $runtime = -1 }
    Add-Content -LiteralPath $log -Value "Synthetic runtime exit: $runtime"
    if ($runtime -ne 0) { throw "Full Auto compiled the synthetic test but it could not run (exit $runtime). Update the Microsoft Visual C++ x64 Redistributable and Build Tools, then retry. Details: $log" }
    Write-Output 'Full Auto Windows CMake/Ninja, MSVC ABI and C++ runtime compatibility passed.'
}

# Validate immutable shipped source and SDK files, not mutable settings or saves.
function Assert-FullAutoSourceInventory([string]$ManifestPath) {
    if (!(Test-Path -LiteralPath $ManifestPath -PathType Leaf)) { throw 'Full Auto source/SDK inventory is missing. Extract a fresh tools ZIP and retry.' }
    $inventory = Get-Content -LiteralPath $ManifestPath -Raw | ConvertFrom-Json
    if ($inventory.schema -ne 1 -or $inventory.architecture -ne 'x64' -or $inventory.sdk -ne '0.16.0' -or @($inventory.files).Count -lt 1) { throw 'Full Auto source/SDK inventory is invalid.' }
    $bundle = Split-Path -Parent (Split-Path -Parent $ManifestPath)
    $seen = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($row in $inventory.files) {
        $name = [string]$row.path
        if ($name -cnotmatch '^(port/|tools/sdk/|tools/(build-full-auto|full-auto-build-preflight|windows-build-tools|Stage-FullAuto016Hooks|Install-FullAutoDiscordRuntime)\.ps1$|tools/discord-runtime/(discord_partner_sdk\.dll|full_auto_discord_bridge\.dll|full_auto_discord_activity_bridge_v2\.dll|License-Notices\.txt)$|tools/vr/(FullAutoVrScreen\.exe|LICENSE-OpenXR\.txt|LICENSE-JsonCpp\.txt|OPENXR-NOTICE\.txt)$|tools/full-auto-016-hooks\.json$)' -or $name -match '(^|/)\.\.?(/|$)|[\\:\x00-\x1f]' -or !$seen.Add($name) -or $row.sha256 -cnotmatch '^[a-f0-9]{64}$') { throw "Invalid Full Auto source/SDK inventory entry: $name" }
        $file = Join-Path $bundle $name
        if (!(Test-Path -LiteralPath $file -PathType Leaf) -or (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant() -ne $row.sha256) { throw "Full Auto source/SDK file is missing or damaged: $name. Extract a fresh tools ZIP and retry." }
    }
    Write-Output 'Full Auto source and SDK file integrity passed.'
}
