Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..\..')
$fail = @()
function Assert-True([bool]$Cond,[string]$Name){ if($Cond){ Write-Host "PASS: $Name" } else { Write-Host "FAIL: $Name"; $script:fail += $Name } }
function Get-Text([string]$Rel){ return [IO.File]::ReadAllText((Join-Path $root $Rel)) }

$wf = Get-Text '.github/workflows/test-phase753i8-bho-loader-diagnostics.yml'
Assert-True ($wf.Contains('YES_AUTHORIZE_PHASE753I8_DISPOSABLE_BHO_DIAGNOSTICS')) 'workflow has exact I.8 auth gate'
Assert-True ($wf.Contains('workflow_dispatch:')) 'workflow dispatch present'
Assert-True ($wf.Contains('HklmBhoExperiment.ps1')) 'workflow uses I.6 scope helper'
Assert-True ($wf.Contains('always()') -and $wf.Contains('rollback')) 'workflow has always rollback'
Assert-True ($wf.Contains('Microsoft-Windows-Kernel-Process')) 'workflow uses Kernel-Process ETW provider (I.9 fix)'
Assert-True (-not $wf.Contains('--no-sandbox')) 'workflow has no --no-sandbox'
Assert-True (-not $wf.Contains('HKCU:')) 'workflow has no HKCU writes'

$mod = Get-Text 'Development/Phase75/src/atl/AtlModule.cpp'
Assert-True ($mod.Contains('OBJECT_ENTRY_AUTO(phase75::atl::CLSID_RebornBhoAtl, RebornAtlBho)')) 'module maps BHO CLSID'
Assert-True ($mod.Contains('OBJECT_ENTRY_AUTO(phase75::atl::CLSID_RebornDocObject, RebornDocObject)')) 'module maps DocObject CLSID'
Assert-True ($mod.Contains('PROCESS_ATTACH') -and $mod.Contains('PROCESS_DETACH')) 'DllMain logs attach/detach'
Assert-True ($mod.Contains('DllGetClassObject') -and $mod.Contains('clsid=') -and $mod.Contains('iid=')) 'DllGetClassObject logs CLSID/IID/HR'
Assert-True ($mod.Contains('CreateFileA') -and $mod.Contains('WriteFile')) 'uses Win32 file logging (not iostream)'

$def = Get-Text 'Development/Phase75/src/atl/Phase75AtlIeIntegration.def'
foreach($e in 'DllCanUnloadNow','DllGetClassObject','DllRegisterServer','DllUnregisterServer'){ Assert-True ($def.Contains($e)) "def exports $e" }

$ids = Get-Text 'Development/Phase75/src/atl/AtlIds.h'
Assert-True ($ids.Contains('0xd7a4b8c1, 0x6d31, 0x4f2a') -and $ids.Contains('0x0, 0x0, 0x0, 0x0, 0x1')) 'BHO CLSID preserved'
Assert-True ($ids.Contains('0xd7a4b8c1, 0x6d31, 0x4f2a') -and $ids.Contains('0x0, 0x0, 0x0, 0x0, 0x2')) 'DocObject CLSID preserved'

if($fail.Count -gt 0){ Write-Host "RESULT: FAIL ($($fail.Count))"; exit 1 } else { Write-Host "RESULT: PASS (all invariants)" }
