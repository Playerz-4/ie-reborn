Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$fail=@()
function Assert-True([bool]$Cond,[string]$Name){ if($Cond){ Write-Host "PASS: $Name" } else { Write-Host "FAIL: $Name"; $script:fail += $Name } }
$bridge = Get-Content -LiteralPath (Join-Path $root 'Phase75/src/ipc/CefHostIpcBridge.cpp') -Raw
$bridgeH = Get-Content -LiteralPath (Join-Path $root 'Phase75/src/ipc/CefHostIpcBridge.h') -Raw
$agent = Get-Content -LiteralPath (Join-Path $root 'Phase753I95/src/AgentIpcBridge.h') -Raw
$hostSmoke = Get-Content -LiteralPath (Join-Path $root 'Phase753I95/src/IpcHostSmoke.cpp') -Raw
Assert-True ($bridgeH -match 'allow_external_ticket_creation') 'CefHostIpcBridge has external-ticket mode'
Assert-True ($bridge -match 'allow_external_ticket_creation_') 'CefHostIpcBridge implements external-ticket mode'
Assert-True ($bridge -match 'CreateAndRoute') 'external mode creates router ticket'
Assert-True ($agent -match 'IpcClient') 'agent bridge uses existing IpcClient'
Assert-True ($agent -match 'kNavigationRequest') 'agent bridge uses existing protocol message'
Assert-True ($agent -notmatch 'CreateRemoteThread|SetWindowsHookEx|WriteProcessMemory') 'no injection APIs'
Assert-True ($hostSmoke -match 'IpcServer') 'host smoke uses IpcServer'
Assert-True ($hostSmoke -match 'LoggingBridge' -or $hostSmoke -match 'CefHostIpcBridge') 'host smoke uses bridge'
if($fail.Count -gt 0){ Write-Host "RESULT: FAIL ($($fail.Count))"; exit 1 } else { Write-Host "RESULT: PASS (all checks)" }



