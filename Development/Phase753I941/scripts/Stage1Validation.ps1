Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$fail=@()
function Assert-True([bool]$Cond,[string]$Name){ if($Cond){ Write-Host "PASS: $Name" } else { Write-Host "FAIL: $Name"; $script:fail += $Name } }
$main = Get-Content -LiteralPath (Join-Path $root 'Phase753I94/src/IntegrationAgent/main.cpp') -Raw
$wf = Get-Content -LiteralPath (Join-Path $root 'Phase753I941/workflows/phase753i941-x1-debug-rerun.yml') -Raw
Assert-True ($main -match 'msg.wParam == timer') 'timer uses returned timer id (bugfix)'
Assert-True ($main -match 'MESSAGE_LOOP_START') 'logs message loop start'
Assert-True ($main -match 'HEARTBEAT') 'has heartbeat'
Assert-True ($main -match 'ENUM_SCAN_BEGIN') 'logs scan begin'
Assert-True ($main -match 'ENUM_SCAN_COMPLETE') 'logs scan complete'
Assert-True ($main -match 'TIMER_CREATED') 'logs timer creation'
Assert-True ($main -match 'EVENT_ADVISE_SUCCESS') 'logs advise success'
Assert-True ($main -notmatch 'CreateRemoteThread|SetWindowsHookEx|WriteProcessMemory|RegSetValue|RegCreateKey') 'no injection/registry-write APIs'
Assert-True ($wf -match 'YES_AUTHORIZE_PHASE753I941_X1_DEBUG_RERUN_DISPOSABLE') 'workflow has exact I941 auth gate'
Assert-True ($wf -notmatch 'schedule:|push:') 'workflow not scheduled/push-triggered'
if($fail.Count -gt 0){ Write-Host "RESULT: FAIL ($($fail.Count))"; exit 1 } else { Write-Host "RESULT: PASS (all checks)" }
