Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
$fail=@()
function Assert-True([bool]$Cond,[string]$Name){ if($Cond){ Write-Host "PASS: $Name" } else { Write-Host "FAIL: $Name"; $script:fail += $Name } }
# key source files exist (read-only)
$paths = @(
  'Development/Phase75/src/atl/AtlBho.h',
  'Development/Phase75/src/atl/AtlBho.cpp',
  'Development/Phase75/src/ipc/BhoIpcBridge.h',
  'Development/Phase75/src/ipc/BhoIpcBridge.cpp',
  'Development/Phase75/src/router/NavigationRouter.h',
  'Development/Phase753I92/reports/HKCU_BHO_DISCOVERY_FEASIBILITY.md',
  'Development/Phase753I9/Rerun/ie_diag.txt'
)
foreach($p in $paths){ Assert-True (Test-Path (Join-Path $root $p)) "exists: $p" }
# BHO uses DWebBrowserEvents2 / IWebBrowser2 (reusable event model)
$bho = Get-Content -LiteralPath (Join-Path $root 'Development/Phase75/src/atl/AtlBho.h') -Raw
Assert-True ($bho -match 'DIID_DWebBrowserEvents2') 'BHO sinks DWebBrowserEvents2'
Assert-True ($bho -match 'IWebBrowser2') 'BHO uses IWebBrowser2'
Assert-True ($bho -match 'IObjectWithSite') 'BHO implements IObjectWithSite'
# no injection/hook bypass indicators in atl BHO source
$cpp = Get-Content -LiteralPath (Join-Path $root 'Development/Phase75/src/atl/AtlBho.cpp') -Raw
Assert-True ($cpp -notmatch 'CreateRemoteThread|SetWindowsHookEx|WriteProcessMemory') 'no DLL injection/hook APIs in AtlBho.cpp'
# I.3 evidence confirms HKCU COM S_OK but IE no load
$cocreate = Get-Content -LiteralPath (Join-Path $root 'Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/cocreate.txt') -Raw
Assert-True ($cocreate -match 'COCREATE_HRESULT=0x00000000') 'I.3 HKCU COM activation S_OK'
$ie3 = Get-Content -LiteralPath (Join-Path $root 'Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/ie_test.txt') -Raw
Assert-True ($ie3 -match 'BHO_MODULE_LOADED=False') 'I.3 HKCU discovery did not load BHO'
if($fail.Count -gt 0){ Write-Host "RESULT: FAIL ($($fail.Count))"; exit 1 } else { Write-Host "RESULT: PASS (all checks)" }
