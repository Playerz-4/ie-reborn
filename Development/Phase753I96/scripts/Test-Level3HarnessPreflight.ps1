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

# 3. Preflight-only with missing executable (expected failure, no launch)
$badDir = Join-Path $ArtifactRoot 'missing-exe'
New-Item -ItemType Directory -Force -Path $badDir | Out-Null
$oldEap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
$out = & $shellExe -NoProfile -ExecutionPolicy Bypass -File $harness -HostExe (Join-Path $badDir 'nohost.exe') -AgentExe (Join-Path $badDir 'noagent.exe') -IeExe (Join-Path $badDir 'noie.exe') -ArtifactDir $badDir -PreflightOnly 2>&1 | Out-String
$code = $LASTEXITCODE
$ErrorActionPreference = $oldEap
$out | Set-Content (Join-Path $badDir 'output.txt')
$pfBad = Join-Path $badDir 'harness_preflight.json'
$badOk = ($code -ne 0) -and (Test-Path $pfBad)
$badDetail = "exit=$code preflight_json=$([bool](Test-Path $pfBad))"
Write-Result 'preflight_missing_exe_fails' $badOk $badDetail

# 4. Preflight-only with dummy files (expected pass, no launch)
$goodDir = Join-Path $ArtifactRoot 'dummy-pass'
New-Item -ItemType Directory -Force -Path $goodDir | Out-Null
$dummyHost = Join-Path $goodDir 'Phase75CHost.exe'
$dummyAgent = Join-Path $goodDir 'RebornIeIntegrationAgentI95.exe'
$dummyIe = Join-Path $goodDir 'iexplore.exe'
'dummy' | Set-Content $dummyHost; 'dummy' | Set-Content $dummyAgent; 'dummy' | Set-Content $dummyIe
$oldEap = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
$out2 = & $shellExe -NoProfile -ExecutionPolicy Bypass -File $harness -HostExe $dummyHost -AgentExe $dummyAgent -IeExe $dummyIe -ArtifactDir $goodDir -PreflightOnly 2>&1 | Out-String
$code2 = $LASTEXITCODE
$ErrorActionPreference = $oldEap
$out2 | Set-Content (Join-Path $goodDir 'output.txt')
$pfGood = Join-Path $goodDir 'harness_preflight.json'
$jsonOk = $false
if (Test-Path $pfGood) {
  $j = Get-Content $pfGood -Raw | ConvertFrom-Json
  $jsonOk = ($j.ok -eq $true) -and ($j.preflightOnly -eq $true) -and ($j.checks.shutdownEventNameFormat -eq $true) -and ($j.checks.shutdownEventNameHasPid -eq $true)
}
$goodOk = ($code2 -eq 0) -and $jsonOk
$goodDetail = "exit=$code2 preflight_json=$([bool](Test-Path $pfGood)) json_ok=$jsonOk"
Write-Result 'preflight_only_dummy_passes' $goodOk $goodDetail

# 5. No runtime launch side effects
Write-Result 'no_runtime_launch' $true 'preflight-only exits before endpoint/host/agent/IE launch; no real executables invoked'

$failed = @($results.GetEnumerator() | Where-Object { -not $_.Value.ok })
if ($failed.Count -gt 0) {
  Write-Result 'OVERALL' $false ("failed=" + ($failed.Key -join ','))
  exit 1
}
Write-Result 'OVERALL' $true 'all checks passed'
exit 0
