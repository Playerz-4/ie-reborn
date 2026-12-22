<#
.SYNOPSIS
    Builds IE Reborn for Windows.

.DESCRIPTION
    Downloads and verifies the pinned Chromium distribution (when it is not
    present yet), configures CMake and builds the browser for x64 and/or x86.
    The result is staged in Development/build/stage/<arch>.

.PARAMETER Architecture
    "x64", "x86" or "Both".

.PARAMETER Configuration
    CMake configuration, "Release" or "Debug".

.PARAMETER SkipDownload
    Do not try to fetch the Chromium distribution; fail if it is missing.
#>
[CmdletBinding()]
param(
    [ValidateSet('x64', 'x86', 'Both')]
    [string]$Architecture = 'Both',
    [string]$Configuration = 'Release',
    [switch]$SkipDownload
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$repo = Split-Path -Parent $PSScriptRoot
$dev = Join-Path $repo 'Development'

function Find-CMake {
    $cmd = Get-Command cmake.exe -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $candidates = @(
        (Join-Path $env:ProgramFiles 'CMake\bin\cmake.exe'),
        (Join-Path ${env:ProgramFiles(x86)} 'CMake\bin\cmake.exe')
    )
    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path $candidate)) { return $candidate }
    }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $path = & $vswhere -latest -products * -property installationPath
        if ($path) {
            $candidate = Join-Path $path 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
            if (Test-Path $candidate) { return $candidate }
        }
    }
    throw 'CMake not found. Install the Visual Studio component "C++ CMake tools for Windows" or Kitware CMake.'
}

function Get-PinnedVersion {
    $pinPath = Join-Path $dev 'Chromium/chromium-version.json'
    if (-not (Test-Path $pinPath)) { throw "The Chromium pin file '$pinPath' is missing." }
    $pin = Get-Content $pinPath -Raw | ConvertFrom-Json
    if (-not $pin.cef_version) { throw 'The Chromium pin file does not define cef_version.' }
    return $pin
}

function Resolve-CefRoot([string]$Arch) {
    $platform = if ($Arch -eq 'x64') { 'windows64' } else { 'windows32' }
    $dest = Join-Path $dev "cef\$platform"

    if (Test-Path (Join-Path $dest 'include/cef_app.h')) {
        Write-Host "Using the Chromium distribution already present in $dest"
        return $dest
    }

    if ($SkipDownload) {
        throw "No Chromium distribution found in $dest and -SkipDownload was given."
    }

    $pin = Get-PinnedVersion
    Write-Host "Downloading the pinned Chromium distribution ($($pin.cef_version))..."
    & (Join-Path $repo 'Build/Get-CefDistribution.ps1') `
        -Version $pin.cef_version -Platform $platform -Destination $dest
    return $dest
}

function Build-Arch([string]$Arch) {
    $cmake = Find-CMake
    $cefRoot = Resolve-CefRoot $Arch
    $generatorDir = Join-Path $dev "build\cmake-$Arch"
    $stage = Join-Path $dev "build\stage\$Arch"
    New-Item -ItemType Directory -Force $stage | Out-Null

    $generatorArg = if ($Arch -eq 'x64') { @('-A', 'x64') } else { @('-A', 'Win32') }

    Write-Host "Configuring $Arch..."
    & $cmake -S $repo -B $generatorDir @generatorArg "-DCEF_ROOT=$cefRoot" '-DUSE_SANDBOX=ON'
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed for $Arch" }

    Write-Host "Building $Arch..."
    & $cmake --build $generatorDir --config $Configuration --target IERebornBHO IERebornBrowser
    if ($LASTEXITCODE -ne 0) { throw "Build failed for $Arch" }

    $binaryDir = Join-Path $generatorDir $Configuration
    Get-ChildItem $binaryDir -File | Where-Object {
        $_.Extension -in @('.dll', '.exe', '.pak', '.bin', '.dat', '.json') -or $_.Name -like 'icudtl*'
    } | Copy-Item -Destination $stage -Force
    if (Test-Path (Join-Path $binaryDir 'locales')) {
        Copy-Item (Join-Path $binaryDir 'locales') (Join-Path $stage 'locales') -Recurse -Force
    }

    foreach ($required in @('IERebornBHO.dll', 'IERebornBrowser.dll', 'IERebornBrowser.exe', 'libcef.dll')) {
        if (-not (Test-Path (Join-Path $stage $required))) { throw "Missing build output: $Arch\$required" }
    }
    Write-Host "Staged $Arch -> $stage"
}

function Build-Tests {
    $cmake = Find-CMake
    $generatorDir = Join-Path $dev 'build\tests'
    Write-Host 'Configuring the unit tests...'
    & $cmake -S $repo -B $generatorDir -A x64 '-DIERB_BUILD_BROWSER=OFF'
    if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed for the unit tests' }
    & $cmake --build $generatorDir --config $Configuration --target IERebornTests
    if ($LASTEXITCODE -ne 0) { throw 'The unit test runner failed to build' }

    $runner = Join-Path $generatorDir "tests\$Configuration\IERebornTests.exe"
    if (-not (Test-Path $runner)) { $runner = Join-Path $generatorDir 'tests\IERebornTests.exe' }
    if (-not (Test-Path $runner)) { throw 'The IERebornTests executable was not produced.' }

    Write-Host 'Running the unit tests...'
    & $runner
    if ($LASTEXITCODE -ne 0) { throw "The unit tests failed with exit code $LASTEXITCODE." }
}

if ($Architecture -in @('x64', 'Both')) { Build-Arch 'x64' }
if ($Architecture -in @('x86', 'Both')) { Build-Arch 'x86' }
Build-Tests

$icons = Join-Path $dev 'scripts/Create-Icons.ps1'
if (Test-Path $icons) { & $icons }

Write-Host 'Build complete.'
