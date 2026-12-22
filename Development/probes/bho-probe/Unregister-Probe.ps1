# Removes the IE Reborn BHO probe registration (HKCU only).
$ErrorActionPreference = 'Stop'
$clsid = '{D7B5A1C2-4E6F-4D8A-9B10-2C3D4E5F6A70}'
$clsidKey = "HKCU:\Software\Classes\CLSID\$clsid"
$bhoKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$clsid"
Remove-Item -Path $bhoKey -Recurse -ErrorAction SilentlyContinue
Remove-Item -Path $clsidKey -Recurse -ErrorAction SilentlyContinue
Write-Host "Removed IE Reborn BHO probe registration (HKCU only)."
Write-Host "Log remains at: $env:LOCALAPPDATA\IE-Reborn\probe-bho.log"
