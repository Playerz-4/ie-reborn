# Regression test: Level 2 loopback endpoint must remain alive after serving the
# exact test URL so CEF incidental follow-up requests (e.g. favicon) do not hit
# ERR_CONNECTION_REFUSED due to premature listener shutdown (root cause of run 52161478199).
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$testId = 'regression-endpoint-lifecycle'
$port = 31339
$log = Join-Path $env:TEMP "level2-endpoint-regression-$([guid]::NewGuid().ToString('N')).log"
$stdout = Join-Path $env:TEMP "level2-endpoint-regression-$([guid]::NewGuid().ToString('N')).out.log"
$stderr = Join-Path $env:TEMP "level2-endpoint-regression-$([guid]::NewGuid().ToString('N')).err.log"
$script = Join-Path $PSScriptRoot 'Start-Level2LoopbackEndpoint.ps1'

$proc = $null
try {
  $shellExe = if (Get-Command pwsh -ErrorAction SilentlyContinue) { 'pwsh' } else { 'powershell' }
  $proc = Start-Process -FilePath $shellExe -ArgumentList @(
    '-NoProfile','-ExecutionPolicy','Bypass','-File',$script,
    '-TestId',$testId,'-Port',"$port",'-EvidenceFile',$log,'-MaxRequests','100'
  ) -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru

  $deadline = (Get-Date).AddSeconds(20)
  $ready = $false
  while ((Get-Date) -lt $deadline) {
    if (Test-Path $stdout) {
      $out = Get-Content $stdout -Raw -ErrorAction SilentlyContinue
      if ($out -match 'LEVEL2_LOOPBACK_READY') { $ready = $true; break }
    }
    Start-Sleep -Milliseconds 200
  }
  if (-not $ready) { throw 'endpoint not ready' }

  $url = "http://127.0.0.1:$port/phase753-level2/$testId"
  $r1 = Invoke-WebRequest -Uri $url -UseBasicParsing -TimeoutSec 10
  if ($r1.StatusCode -ne 200) { throw "expected 200, got $($r1.StatusCode)" }
  if ($r1.Content -notmatch 'IE-REBORN-LEVEL2 OK') { throw 'unexpected body' }

  # Simulate incidental follow-up request after the main navigation response.
  # Uses an in-prefix path so the request reaches this listener (not just HTTP.sys).
  try {
    $r2 = Invoke-WebRequest -Uri "http://127.0.0.1:$port/phase753-level2/favicon.ico" -UseBasicParsing -TimeoutSec 10 -ErrorAction Stop
    $code2 = [int]$r2.StatusCode
  } catch {
    if ($_.Exception.Response) {
      $resp = $_.Exception.Response
      $code2 = [int]$resp.StatusCode
    } else { throw }
  }
  if ($code2 -ne 404) { throw "expected 404 for incidental request, got $code2" }

  # Confirm endpoint still alive and serves the test URL again (idempotent evidence path).
  $r3 = Invoke-WebRequest -Uri $url -UseBasicParsing -TimeoutSec 10
  if ($r3.StatusCode -ne 200) { throw "expected 200 on second target request, got $($r3.StatusCode)" }

  Start-Sleep -Milliseconds 300
  $served = Get-Content $log -Raw
  if ($served -notmatch 'SERVED .*status=200 .*request_count=1') { throw 'missing first served evidence' }
  if ($served -notmatch 'UNEXPECTED .*url=http://127\.0\.0\.1:31339/phase753-level2/favicon\.ico status=404') { throw 'missing incidental request evidence' }
  if ($served -notmatch 'SERVED .*status=200 .*request_count=2') { throw 'missing second served evidence / endpoint exited early' }
  if ($proc.HasExited) { throw "endpoint exited early with code $($proc.ExitCode)" }

  Write-Host 'PASS endpoint stays alive after first served request and logs follow-up requests'
  exit 0
}
finally {
  if ($proc -and -not $proc.HasExited) {
    try { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue } catch {}
  }
  Remove-Item $log,$stdout,$stderr -ErrorAction SilentlyContinue
}




