[CmdletBinding()]
param(
    [string]$Url = 'https://example.com',
    [switch]$Launch
)

$ErrorActionPreference = 'Stop'
$dev = Split-Path -Parent $PSScriptRoot
$stageRoot = Join-Path $dev 'build\stage'
$bho = '{49255D8D-9D2A-4BFB-868F-4A26EA97D73E}'

$ok = $true
foreach ($arch in @('x64','x86')) {
    $stage = Join-Path $stageRoot $arch
    foreach ($file in @('IERebornBHO.dll','IERebornBrowser.dll','IERebornBrowser.exe','libcef.dll','icudtl.dat','resources.pak')) {
        if (-not (Test-Path (Join-Path $stage $file))) {
            Write-Error "Missing $arch\$file"
            $ok = $false
        }
    }
}

$regKeys = @(
    "HKCU:\Software\Classes\CLSID\$bho\InprocServer32",
    "HKCU:\Software\Classes\Wow6432Node\CLSID\$bho\InprocServer32",
    "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$bho"
)
foreach ($key in $regKeys) {
    if (-not (Test-Path $key)) {
        Write-Warning "Not registered: $key"
        $ok = $false
    }
}

if (-not $ok) { throw 'Preflight checks failed. Run Build.ps1 and Enable-IEReborn.ps1 first.' }
Write-Host 'Preflight checks passed.'
Write-Host 'Restart IE completely, then press F12 in the content area to verify DevTools.'
Write-Host 'Check %LOCALAPPDATA%\IE-Reborn\cef.log for CEF startup diagnostics.'

if ($Launch) {
    $ie = Join-Path ${env:ProgramFiles} 'Internet Explorer\iexplore.exe'
    if (-not (Test-Path $ie)) { $ie = Join-Path ${env:ProgramFiles(x86)} 'Internet Explorer\iexplore.exe' }
    if (-not (Test-Path $ie)) { throw 'Internet Explorer executable not found.' }
    Start-Process -FilePath $ie -ArgumentList $Url
    Start-Sleep -Seconds 3
    $hosts = Get-Process IERebornBrowser -ErrorAction SilentlyContinue
    if (-not $hosts) { Write-Warning 'IERebornBrowser.exe is not running. Check cef.log.' }
    else { Write-Host "CEF host processes: $($hosts.Count)" }
}
