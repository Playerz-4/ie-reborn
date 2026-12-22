# Registers the IE Reborn BHO probe (per-user HKCU only). Reversible.
param([string]$DllPath = (Join-Path $PSScriptRoot '..\..\build\probes\bho-probe\Release\IERebornBHOProbe.dll'))
$ErrorActionPreference = 'Stop'
$clsid = '{D7B5A1C2-4E6F-4D8A-9B10-2C3D4E5F6A70}'
if (!(Test-Path $DllPath)) { throw "DLL not found: $DllPath. Build the probe first." }
$DllPath = (Resolve-Path $DllPath).Path
$clsidKey = "HKCU:\Software\Classes\CLSID\$clsid"
$bhoKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$clsid"
New-Item -Path "$clsidKey\InprocServer32" -Force | Out-Null
Set-ItemProperty -Path $clsidKey -Name '(default)' -Value 'IEReborn BHO Probe'
Set-ItemProperty -Path "$clsidKey\InprocServer32" -Name '(default)' -Value $DllPath
Set-ItemProperty -Path "$clsidKey\InprocServer32" -Name 'ThreadingModel' -Value 'Apartment'
New-Item -Path $bhoKey -Force | Out-Null
Set-ItemProperty -Path $bhoKey -Name '(default)' -Value 'IE Reborn BHO Probe'
Set-ItemProperty -Path $bhoKey -Name 'NoExplorer' -Value '1'
Write-Host "Registered IE Reborn BHO probe (HKCU only)."
Write-Host "CLSID: $clsid"
Write-Host "DLL:   $DllPath"
Write-Host "Log:   $env:LOCALAPPDATA\IE-Reborn\probe-bho.log"
