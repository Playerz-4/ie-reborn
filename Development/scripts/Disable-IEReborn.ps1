[CmdletBinding()]
param(
    [switch]$RemoveData
)

$ErrorActionPreference = 'Stop'
$dev = Split-Path -Parent $PSScriptRoot

$bho = '{49255D8D-9D2A-4BFB-868F-4A26EA97D73E}'
$buttonGuids = @(
    '{10116B00-E95D-4AB0-9FBA-F5F0F4847702}',
    '{4220F79E-8F82-4C48-A555-EFFB78079C01}',
    '{5A9B86D6-B518-4CB2-8F11-66F807AE8F59}',
    '{69A3856E-6E22-4E2C-BB5F-5BA44E07DDA3}'
)

$keys = @()
foreach ($g in @($bho) + $buttonGuids) {
    $keys += "HKCU:\Software\Classes\CLSID\$g"
    $keys += "HKCU:\Software\Classes\Wow6432Node\CLSID\$g"
}
$keys += "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$bho"
$keys += "HKCU:\Software\Wow6432Node\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$bho"
foreach ($g in $buttonGuids) {
    $keys += "HKCU:\Software\Microsoft\Internet Explorer\Extensions\$g"
    $keys += "HKCU:\Software\Wow6432Node\Microsoft\Internet Explorer\Extensions\$g"
}

foreach ($key in $keys) {
    if (Test-Path $key) {
        Remove-Item -Path $key -Recurse -Force
        Write-Host "Removed $key"
    }
}

if ($RemoveData) {
    $data = Join-Path $env:LOCALAPPDATA 'IE-Reborn'
    if (Test-Path $data) {
        Remove-Item -Path $data -Recurse -Force
        Write-Host "Removed profile data: $data"
    }
} else {
    Write-Host 'Profile data was kept. Delete %LOCALAPPDATA%\IE-Reborn manually only when you no longer need it.'
}

Write-Host 'Disabled IE Reborn. Restart Internet Explorer completely.'
