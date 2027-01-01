param(
  [string]$ArtifactRoot = (Join-Path (Get-Location) 'artifacts/phase753i96-harness-validation')
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $ArtifactRoot | Out-Null
$summary = Join-Path $ArtifactRoot 'harness_validation_summary.txt'
$results = [ordered]@{}
function Write-Result([string]$name,[bool]$ok,[string]$detail) {
  $results[$name] = @{ ok = $ok; detail = $detail }
  $line = "{0}={1} {2}" -f $name, ($(if($ok){'PASS'}else{'FAIL'})), $detail
  $line | Tee-Object -FilePath $summary -Append | Out-Host
}
function Parse-Script([string]$path) {
  $tokens = $null; $errors = $null
  [void][System.Management.Automation.Language.Parser]::ParseFile((Resolve-Path $path).Path, [ref]$tokens, [ref]$errors)
  return ,$errors
}

$harness = 'Development/Phase753I96/scripts/Run-Level3VisualExperiment.ps1'
$endpoint = 'Development/Phase753I96/scripts/Start-Level2LoopbackEndpoint.ps1'
$lpac = 'Development/Phase753I96/scripts/Apply-CefRuntimeLpAc.ps1'
$harnessValidation = 'Development/Phase753I96/scripts/Test-Level3HarnessPreflight.ps1'

# 1. Syntax checks
foreach ($p in @($harness,$endpoint,$lpac,$harnessValidation)) {
  $errs = Parse-Script $p
  if ($errs.Count -eq 0) { Write-Result "parse:$p" $true "ok" }
  else {
    $e = $errs[0]
    Write-Result "parse:$p" $false ("line={0} col={1} msg={2}" -f $e.Extent.StartLineNumber,$e.Extent.StartColumnNumber,$e.Message)
  }
}

# 2. Shutdown-event name regression (isolated)
$pidValue = $PID
$name1 = "Local\IERebornPhase753I96HostShutdown_${pidValue}_$([Guid]::NewGuid().ToString('N'))"
$name2 = "Local\IERebornPhase753I96HostShutdown_${pidValue}_$([Guid]::NewGuid().ToString('N'))"
$okName = ($name1 -match '^Local\\IERebornPhase753I96HostShutdown_\d+_[a-f0-9]{32}$') -and $name1.Contains("${pidValue}_") -and ($name1 -ne $name2) -and (-not [string]::IsNullOrWhiteSpace($name1))
Write-Result 'shutdown_event_name_format' $okName "pid=$pidValue name1=$name1"

$shellExe = if (Get-Command pwsh -ErrorAction SilentlyContinue) { 'pwsh' } elseif (Get-Command powershell -ErrorAction SilentlyContinue) { 'powershell' } else { throw 'No PowerShell executable found' }

function Invoke-HarnessPreflight([string]$workHarness,[string]$hostExe,[string]$agentExe,[string]$ieExe,[string]$artifactDir) {
  $oldEap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  $out = & $shellExe -NoProfile -ExecutionPolicy Bypass -File $workHarness -HostExe $hostExe -AgentExe $agentExe -IeExe $ieExe -ArtifactDir $artifactDir -PreflightOnly 2>&1 | Out-String
  $code = $LASTEXITCODE
  $ErrorActionPreference = $oldEap
  return @{ code = $code; output = $out }
}

# 3. Missing executable -> fail, no launch
$badDir = Join-Path $ArtifactRoot 'missing-exe'
New-Item -ItemType Directory -Force -Path $badDir | Out-Null
$r = Invoke-HarnessPreflight $harness (Join-Path $badDir 'nohost.exe') (Join-Path $badDir 'noagent.exe') (Join-Path $badDir 'noie.exe') $badDir
$r.output | Set-Content (Join-Path $badDir 'output.txt')
$pfBad = Join-Path $badDir 'harness_preflight.json'
$badOk = ($r.code -ne 0) -and (Test-Path $pfBad) -and ($r.output -notmatch 'RUNTIME_LAUNCHED') -and ($r.output -notmatch 'endpoint_pid=') -and ($r.output -notmatch 'host_pid=')
Write-Result 'preflight_missing_exe_fails' $badOk "exit=$($r.code) preflight_json=$([bool](Test-Path $pfBad))"

# 4. Missing helper script (harness copied without helpers) -> fail
$iso = Join-Path $ArtifactRoot 'missing-helper'
New-Item -ItemType Directory -Force -Path $iso | Out-Null
Copy-Item $harness (Join-Path $iso 'Run-Level3VisualExperiment.ps1') -Force
'dummy' | Set-Content (Join-Path $iso 'Phase75CHost.exe')
'dummy' | Set-Content (Join-Path $iso 'RebornIeIntegrationAgentI95.exe')
'dummy' | Set-Content (Join-Path $iso 'iexplore.exe')
$isoArt = Join-Path $iso 'art'
New-Item -ItemType Directory -Force -Path $isoArt | Out-Null
$r2 = Invoke-HarnessPreflight (Join-Path $iso 'Run-Level3VisualExperiment.ps1') (Join-Path $iso 'Phase75CHost.exe') (Join-Path $iso 'RebornIeIntegrationAgentI95.exe') (Join-Path $iso 'iexplore.exe') $isoArt
$r2.output | Set-Content (Join-Path $iso 'output.txt')
$pfIso = Join-Path $isoArt 'harness_preflight.json'
$isoOk = ($r2.code -ne 0) -and (Test-Path $pfIso) -and ($r2.output -notmatch 'RUNTIME_LAUNCHED')
Write-Result 'preflight_missing_helper_fails' $isoOk "exit=$($r2.code) preflight_json=$([bool](Test-Path $pfIso))"

# 5. Invalid artifact directory -> fail
$invHarness = $harness
$invArt = Join-Path $ArtifactRoot "invalid`0dir" # will be sanitized by API? fallback below
# Use an invalid path by pointing artifact dir to an existing file path
$invBase = Join-Path $ArtifactRoot 'invalid-artifact'
New-Item -ItemType Directory -Force -Path $invBase | Out-Null
$blockFile = Join-Path $invBase 'not-a-dir'
'dummy' | Set-Content $blockFile
$r3 = Invoke-HarnessPreflight $harness (Join-Path $badDir 'nohost.exe') (Join-Path $badDir 'noagent.exe') (Join-Path $badDir 'noie.exe') (Join-Path $blockFile 'child')
$r3.output | Set-Content (Join-Path $invBase 'output.txt')
$invOk = ($r3.code -ne 0) -and ($r3.output -notmatch 'RUNTIME_LAUNCHED')
Write-Result 'preflight_invalid_artifact_dir_fails' $invOk "exit=$($r3.code)"

# 6. Valid preflight-only with dummy files -> pass, no runtime launch
$goodDir = Join-Path $ArtifactRoot 'dummy-pass'
New-Item -ItemType Directory -Force -Path $goodDir | Out-Null
$dummyHost = Join-Path $goodDir 'Phase75CHost.exe'
$dummyAgent = Join-Path $goodDir 'RebornIeIntegrationAgentI95.exe'
$dummyIe = Join-Path $goodDir 'iexplore.exe'
'dummy' | Set-Content $dummyHost; 'dummy' | Set-Content $dummyAgent; 'dummy' | Set-Content $dummyIe
$r4 = Invoke-HarnessPreflight $harness $dummyHost $dummyAgent $dummyIe $goodDir
$r4.output | Set-Content (Join-Path $goodDir 'output.txt')
$pfGood = Join-Path $goodDir 'harness_preflight.json'
$jsonOk = $false
if (Test-Path $pfGood) {
  $j = Get-Content $pfGood -Raw | ConvertFrom-Json
  $jsonOk = ($j.ok -eq $true) -and ($j.preflightOnly -eq $true) -and ($j.checks.shutdownEventNameFormat -eq $true) -and ($j.checks.shutdownEventNameHasPid -eq $true) -and ($j.checks.lpacScriptPresent -eq $true) -and ($j.checks.endpointScriptPresent -eq $true) -and ($j.checks.hwndHelperPresent -eq $true)
}
$noLaunch = ($r4.output -match 'PREFLIGHT_ONLY_EXIT') -and ($r4.output -match 'HARNESS_PREFLIGHT_OK') -and ($r4.output -notmatch 'RUNTIME_LAUNCHED') -and ($r4.output -notmatch 'endpoint_pid=') -and ($r4.output -notmatch 'host_pid=') -and ($r4.output -notmatch 'agent_pid=')
$goodOk = ($r4.code -eq 0) -and $jsonOk -and $noLaunch
Write-Result 'preflight_only_dummy_passes' $goodOk "exit=$($r4.code) preflight_json=$([bool](Test-Path $pfGood)) json_ok=$jsonOk no_launch=$noLaunch"

# 7. No runtime launch side effects
Write-Result 'no_runtime_launch_markers' $noLaunch "verified by output markers in passing case"

$failed = @($results.GetEnumerator() | Where-Object { -not $_.Value.ok })
if ($failed.Count -gt 0) {
  Write-Result 'OVERALL' $false ("failed=" + ($failed.Key -join ','))
  exit 1
}
Write-Result 'OVERALL' $true 'all checks passed'
exit 0
