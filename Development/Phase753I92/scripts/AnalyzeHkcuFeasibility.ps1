Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
$fail=@()
function Assert-True([bool]$Cond,[string]$Name){ if($Cond){ Write-Host "PASS: $Name" } else { Write-Host "FAIL: $Name"; $script:fail += $Name } }
function J([string]$Rel){ return (Get-Content -LiteralPath (Join-Path $root $Rel) -Raw | ConvertFrom-Json) }

# I.3 HKCU plan reconstruction
$i3 = J 'Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/planned_hkcu_values.json'
Assert-True ($i3.Clsid -eq '{D7A4B8C1-6D31-4F2A-9E55-100000000001}') 'I.3 target CLSID matches'
Assert-True ($i3.Keys.Count -eq 4) 'I.3 has 4 keys'
Assert-True (($i3.Keys -join '|') -match 'HKCU:\\Software\\Classes\\CLSID\\') 'I.3 has HKCU COM CLSID key'
Assert-True (($i3.Keys -join '|') -match 'Browser Helper Objects') 'I.3 has HKCU BHO discovery key'
Assert-True (($i3.Keys -join '|') -notmatch 'WOW6432Node') 'I.3 has no WOW6432Node (x64-only)'
Assert-True (($i3.Keys -join '|') -notmatch 'HKLM') 'I.3 has no HKLM'
Assert-True ($i3.DllPath -match 'phase753i1-x64') 'I.3 used x64 DLL only'

# I.6/I.9 HKLM plan shows HKLM dual-arch
$i9 = J 'Development/Phase753I9/Rerun/planned_hklm_values.json'
Assert-True (($i9.Keys -join '|') -match 'HKLM:\\Software\\Classes\\CLSID\\') 'I.9 has HKLM 64-bit CLSID'
Assert-True (($i9.Keys -join '|') -match 'HKLM:\\Software\\WOW6432Node\\Classes\\CLSID\\') 'I.9 has HKLM WOW6432Node CLSID'
Assert-True (($i9.Keys -join '|') -match 'HKLM:\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects') 'I.9 has HKLM 64-bit BHO discovery'
Assert-True (($i9.Keys -join '|') -match 'HKLM:\\Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Browser Helper Objects') 'I.9 has HKLM WOW6432Node BHO discovery'

# I.3 result evidence: COM ok but no IE load
$cocreate = Get-Content -LiteralPath (Join-Path $root 'Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/cocreate.txt') -Raw
Assert-True ($cocreate -match 'COCREATE_HRESULT=0x00000000') 'I.3 CoCreateInstance S_OK'
Assert-True ($cocreate -match 'QI_IObjectWithSite_HRESULT=0x00000000') 'I.3 QI IObjectWithSite S_OK'
$ie = Get-Content -LiteralPath (Join-Path $root 'Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/ie_test.txt') -Raw
Assert-True ($ie -match 'BHO_MODULE_LOADED=False') 'I.3 IE BHO module not loaded'
Assert-True ($ie -notmatch 'BHO_MODULE_LOADED=True') 'I.3 IE BHO module never loaded'
Assert-True ($ie -match 'BHO_ATL_LOG_MISSING') 'I.3 ATL log missing'

# I.9 result evidence: no load under HKLM either
$ie9 = Get-Content -LiteralPath (Join-Path $root 'Development/Phase753I9/Rerun/ie_diag.txt') -Raw
Assert-True ($ie9 -match 'BHO_MODULE_LOADED=False') 'I.9 IE BHO module not loaded'
Assert-True ($ie9 -notmatch 'BHO_MODULE_LOADED=True') 'I.9 IE BHO module never loaded'
Assert-True ($ie9 -match 'BHO_ATL_LOG_MISSING') 'I.9 ATL log missing'

if($fail.Count -gt 0){ Write-Host "RESULT: FAIL ($($fail.Count))"; exit 1 } else { Write-Host "RESULT: PASS (all checks)" }
