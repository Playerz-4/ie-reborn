Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')
$fail=@()
function Assert-True([bool]$Cond,[string]$Name){ if($Cond){ Write-Host "PASS: $Name" } else { Write-Host "FAIL: $Name"; $script:fail += $Name } }
$main = Get-Content -LiteralPath (Join-Path $root 'src/IntegrationAgent/main.cpp') -Raw
$sink = Get-Content -LiteralPath (Join-Path $root 'src/IntegrationAgent/BrowserEventSink.h') -Raw
$wf = Get-Content -LiteralPath (Join-Path $root 'workflows/phase753i94-external-ie-com-automation-x1.yml') -Raw
Assert-True ($main -match 'CLSID_ShellWindows') 'uses CLSID_ShellWindows'
Assert-True ($main -match 'IWebBrowser2') 'uses IWebBrowser2'
Assert-True ($main -match 'DIID_DWebBrowserEvents2') 'uses DIID_DWebBrowserEvents2'
Assert-True ($sink -match 'DISPID_BEFORENAVIGATE2') 'handles BeforeNavigate2'
Assert-True ($sink -match 'DISPID_NAVIGATECOMPLETE2') 'handles NavigateComplete2'
Assert-True ($sink -match 'DISPID_DOCUMENTCOMPLETE') 'handles DocumentComplete'
Assert-True ($sink -match 'DISPID_ONQUIT') 'handles OnQuit'
Assert-True ($main -notmatch 'CreateRemoteThread|SetWindowsHookEx|WriteProcessMemory|RegSetValue|RegCreateKey') 'no injection/registry-write APIs'
Assert-True ($wf -match 'YES_AUTHORIZE_PHASE753I94_EXTERNAL_IE_COM_AUTOMATION_X1_DISPOSABLE') 'workflow has exact auth gate'
Assert-True ($wf -match "workflow_dispatch") 'workflow dispatch only'
Assert-True ($wf -notmatch 'schedule:|push:') 'workflow not scheduled/push-triggered'
Assert-True ($wf -match 'No registry writes') 'workflow declares no registry writes'
# build targets exist
Assert-True (Test-Path (Join-Path $root 'CMakeLists.txt')) 'CMakeLists exists'
Assert-True (Test-Path (Join-Path $root 'src/Common/NavigationEvent.h')) 'NavigationEvent.h exists'
Assert-True (Test-Path (Join-Path $root 'tests/contracts_tests.cpp')) 'contracts test exists'
if($fail.Count -gt 0){ Write-Host "RESULT: FAIL ($($fail.Count))"; exit 1 } else { Write-Host "RESULT: PASS (all checks)" }
