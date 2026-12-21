[CmdletBinding()]
param(
    [ValidateSet('x64','x86','Both')]
    [string]$Architecture = 'Both',
    [string]$Configuration = 'Release'
)

$ErrorActionPreference = 'Stop'
$dev = Split-Path -Parent $PSScriptRoot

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
    throw 'CMake not found. Install Visual Studio component "C++ CMake tools for Windows" or Kitware CMake.'
}

function Find-CefRoot([string]$Arch) {
    $dir = if ($Arch -eq 'x64') { Join-Path $dev 'cef\full64' } else { Join-Path $dev 'cef\full86' }
    $found = Get-ChildItem $dir -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -like 'cef_binary_*_windows*' } |
        Select-Object -First 1
    if (-not $found) { throw "CEF distribution not found under $dir" }
    return $found.FullName
}

function Build-Arch([string]$Arch) {
    $cmake = Find-CMake
    $cefRoot = Find-CefRoot $Arch
    $generatorDir = Join-Path $dev "build\cmake-$Arch"
    $stage = Join-Path $dev "build\stage\$Arch"
    New-Item -ItemType Directory -Force $stage | Out-Null

    $generatorArg = @()
    if ($Arch -eq 'x64') { $generatorArg = @('-A','x64') } else { $generatorArg = @('-A','Win32') }

    Write-Host "Configuring $Arch CEF bridge..."
    & $cmake -S $dev -B $generatorDir @generatorArg "-DCEF_ROOT=$cefRoot" "-DUSE_SANDBOX=ON"
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed for $Arch" }

    Write-Host "Building $Arch CEF bridge..."
    & $cmake --build $generatorDir --config $Configuration --target IERebornBHO IERebornBrowser
    if ($LASTEXITCODE -ne 0) { throw "Build failed for $Arch" }

    $binaryDir = Join-Path $generatorDir $Configuration
    Get-ChildItem $binaryDir -File | Where-Object {
        $_.Extension -in @('.dll','.exe','.pak','.bin','.dat','.json') -or $_.Name -like 'icudtl*'
    } | Copy-Item -Destination $stage -Force
    if (Test-Path (Join-Path $binaryDir 'locales')) {
        Copy-Item (Join-Path $binaryDir 'locales') (Join-Path $stage 'locales') -Recurse -Force
    }

    foreach ($required in @('IERebornBHO.dll','IERebornBrowser.dll','IERebornBrowser.exe','libcef.dll')) {
        if (-not (Test-Path (Join-Path $stage $required))) { throw "Missing build output: $Arch\$required" }
    }
    Write-Host "Staged $Arch -> $stage"
}

if ($Architecture -in @('x64','Both')) { Build-Arch 'x64' }
if ($Architecture -in @('x86','Both')) { Build-Arch 'x86' }
& (Join-Path $PSScriptRoot 'Create-Icons.ps1')
Write-Host 'Build complete.'
