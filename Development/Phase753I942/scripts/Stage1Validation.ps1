Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$fail=@()
function Assert-True([bool]$Cond,[string]$Name){ if($Cond){ Write-Host "PASS: $Name" } else { Write-Host "FAIL: $Name"; $script:fail += $Name } }
$main = Get-Content -LiteralPath (Join-Path $root 'Phase753I94/src/IntegrationAgent/main.cpp') -Raw
$wf = Get-Content -LiteralPath (Join-Path $root 'Phase753I942/workflows/phase753i942-x1-final-acceptance.yml') -Raw
Assert-True ($main -match 'msg.wParam == timer') 'timer uses returned timer id (bugfix)'
Assert-True ($main -match 'rgvarg\[5\]') 'BeforeNavigate2 URL uses rgvarg[5]'
Assert-True ($main -match 'cArgs >= 7') 'BeforeNavigate2 checks 7 args'
Assert-True ($main -match 'rgvarg\[4\]\.vt == VT_I4') 'BeforeNavigate2 reads flags from rgvarg[4]'
Assert-True ($main -match 'HEARTBEAT') 'heartbeat present'
Assert-True ($main -match 'MESSAGE_LOOP_START') 'message loop start logged'
Assert-True ($main -notmatch 'CreateRemoteThread|SetWindowsHookEx|WriteProcessMemory|RegSetValue|RegCreateKey') 'no injection/registry-write APIs'
Assert-True ($wf -match 'YES_AUTHORIZE_PHASE753I942_X1_FINAL_ACCEPTANCE_DISPOSABLE') 'workflow has exact I942 auth gate'
Assert-True ($wf -notmatch 'schedule:|push:') 'workflow not scheduled/push-triggered'
Assert-True ($wf -match 'STANDARD_USER_VERIFICATION_NOT_AVAILABLE') 'workflow records standard-user limitation'
if($fail.Count -gt 0){ Write-Host "RESULT: FAIL ($($fail.Count))"; exit 1 } else { Write-Host "RESULT: PASS (all checks)" }
