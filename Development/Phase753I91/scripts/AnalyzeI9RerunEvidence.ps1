param([string]$RerunDir = (Join-Path $PSScriptRoot '..\..\Phase753I9\Rerun'))
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$fail = @()
function Assert-True([bool]$Cond,[string]$Name){ if($Cond){ Write-Host "PASS: $Name" } else { Write-Host "FAIL: $Name"; $script:fail += $Name } }
$csv = Join-Path $RerunDir 'imageload_tracerpt.csv'
$summary = Join-Path $RerunDir 'imageload_summary.txt'
$diag = Join-Path $RerunDir 'ie_diag.txt'
$rollback = Join-Path $RerunDir 'registry_rollback.json'
$dlls = Join-Path $RerunDir 'dlls.json'
foreach($p in @($csv,$summary,$diag,$rollback,$dlls)){ Assert-True (Test-Path $p) "artifact exists: $(Split-Path $p -Leaf)" }
$sum = Get-Content $summary -Raw
Assert-True ($sum -match '382\s+Microsoft-Windows-Kernel-Process\s+5') 'summary shows 382 ImageLoad events'
Assert-True ($sum -match '73\s+Microsoft-Windows-Kernel-Process\s+6') 'summary shows 73 ImageUnload events'
Assert-True ($sum -match 'Total Events\s+Lost\s+0') 'summary shows 0 lost events'
$csvText = Get-Content $csv -Raw
Assert-True ($csvText -match '0x00000E84') 'trace contains x64 frame PID 3716 (0x00000E84)'
Assert-True ($csvText -match '0x00001624') 'trace contains x86 tab PID 5668 (0x00001624)'
Assert-True (-not ($csvText -match 'Phase75AtlIeIntegration')) 'trace has no Phase75AtlIeIntegration image-load'
Assert-True (-not ($csvText -match 'ie_reborn_bho_atl')) 'trace has no ie_reborn_bho_atl reference'
$diagText = Get-Content $diag -Raw
Assert-True ($diagText -match 'ETW_START_RC=0') 'ETW start RC=0'
Assert-True ($diagText -match 'ETW_STOP_RC=0') 'ETW stop RC=0'
Assert-True ($diagText -match 'BHO_MODULE_LOADED=False') 'module snapshots show BHO not loaded'
Assert-True ($diagText -notmatch 'BHO_MODULE_LOADED=True') 'module snapshots never show BHO loaded'
Assert-True ($diagText -match 'BHO_ATL_LOG_MISSING') 'ATL log missing'
Assert-True ($diagText -match 'LOCAL_REQUEST_SERVED=YES') 'local loopback served'
$rb = Get-Content $rollback -Raw | ConvertFrom-Json
Assert-True ($rb.Ok -eq $true) 'rollback Ok=true'
Assert-True (@($rb.Errors).Count -eq 0) 'rollback errors empty'
Assert-True (@($rb.RemovedValues).Count -eq 8) 'rollback removed 8 values'
Assert-True (@($rb.RemovedKeys).Count -eq 6) 'rollback removed 6 keys'
$d = Get-Content $dlls -Raw | ConvertFrom-Json
Assert-True ($d[0].Machine -eq '0x8664') 'x64 DLL machine'
Assert-True ($d[1].Machine -eq '0x014C') 'x86 DLL machine'
if($fail.Count -gt 0){ Write-Host "RESULT: FAIL ($($fail.Count))"; exit 1 } else { Write-Host "RESULT: PASS (all checks)" }
