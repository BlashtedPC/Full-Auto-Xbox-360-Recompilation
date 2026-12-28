param([string]$BuildDir='build')
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$commit='75c53b6e853dc12c7b3c771edc9c9c841b15faaa'
if (!(Test-Path -LiteralPath 'OpenXR-SDK/.git')) {
    git clone --depth 1 --branch release-1.1.53 https://github.com/KhronosGroup/OpenXR-SDK.git OpenXR-SDK
    if ($LASTEXITCODE) { throw 'OpenXR SDK download failed.' }
}
$actual=git -C OpenXR-SDK rev-parse HEAD
if ($LASTEXITCODE -or $actual -ne $commit) { throw 'OpenXR SDK must match the pinned revision.' }
$rel=git -C OpenXR-SDK status --porcelain --untracked-files=no
if ($LASTEXITCODE -or $rel) { throw 'OpenXR SDK tracked source files have local changes.' }
cmake -S . -B $BuildDir -A x64
if ($LASTEXITCODE) { throw 'Configure failed.' }
cmake --build $BuildDir --config Release --parallel
if ($LASTEXITCODE) { throw 'Compile failed.' }
ctest --test-dir $BuildDir -C Release --output-on-failure
if ($LASTEXITCODE) { throw 'Tests failed.' }
