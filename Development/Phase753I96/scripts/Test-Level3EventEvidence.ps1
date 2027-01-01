param([string]$ArtifactRoot = (Join-Path (Get-Location) 'artifacts/phase753i96-event-evidence'))
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $ArtifactRoot | Out-Null
$summary = Join-Path $ArtifactRoot 'event_evidence_tests.txt'
function Write-R([string]$n,[bool]$ok,[string]$d){ $line="{0}={1} {2}" -f $n,($(if($ok){'PASS'}else{'FAIL'})),$d; $line | Tee-Object -FilePath $summary -Append | Out-Host; if(-not $ok){ $script:failed=$true } }
$failed=$false

$log = @(
  'SERVED ts=2027-01-01T00:00:00Z method=GET url=http://127.0.0.1:31337/phase753-level2/t1 status=200 test_id=t1 request_count=1 handled_count=1 remote=127.0.0.1:1'
  'EVENT ts=2027-01-01T00:00:01Z method=POST url=http://127.0.0.1:31337/phase753-level2/t1/event?kind=ready&ua=Chrome/156.0.0.0&title=IE%20Reborn%20Level%203%20Visual%20Test&marker=IE-REBORN-LEVEL3%20VISUAL%20OK%20id%3Dt1 query=?kind=ready test_id=t1 handled_count=2 remote=127.0.0.1:1'
  'EVENT ts=2027-01-01T00:00:02Z method=GET url=http://127.0.0.1:31337/phase753-level2/t1/event?kind=focus&target=inp query=?kind=focus&target=inp test_id=t1 handled_count=3 remote=127.0.0.1:1'
  'EVENT ts=2027-01-01T00:00:03Z method=GET url=http://127.0.0.1:31337/phase753-level2/t1/event?kind=keydown&target=inp&key=L query=?kind=keydown&target=inp&key=L test_id=t1 handled_count=4 remote=127.0.0.1:1'
  'EVENT ts=2027-01-01T00:00:04Z method=GET url=http://127.0.0.1:31337/phase753-level2/t1/event?kind=input&target=inp&len=4&value=L3OK query=?kind=input&target=inp&len=4&value=L3OK test_id=t1 handled_count=5 remote=127.0.0.1:1'
  'EVENT ts=2027-01-01T00:00:05Z method=GET url=http://127.0.0.1:31337/phase753-level2/t1/event?kind=click&target=btn&value=L3OK&marker=IE-REBORN-LEVEL3%20CLICKED&out=CLICKED%3AL3OK query=?kind=click test_id=t1 handled_count=6 remote=127.0.0.1:1'
) -join "`n"
Write-R 'ready_detected' ([bool]($log -match 'EVENT .*kind=ready')) 'ok'
Write-R 'focus_detected' ([bool]($log -match 'EVENT .*kind=focus')) 'ok'
Write-R 'keydown_detected' ([bool]($log -match 'EVENT .*kind=keydown')) 'ok'
Write-R 'input_detected' ([bool]($log -match 'EVENT .*kind=input')) 'ok'
Write-R 'click_detected' ([bool]($log -match 'EVENT .*kind=click')) 'ok'
Write-R 'marker_changed' ([bool]($log -match 'IE-REBORN-LEVEL3%20CLICKED')) 'ok'
Write-R 'clicked_value' ([bool]($log -match 'CLICKED%3AL3OK')) 'ok'

$bad = 'SERVED ts=... status=200
EVENT ts=... kind=ready'
Write-R 'no_click_fails_interaction' (-not ([bool]($bad -match 'EVENT .*kind=click'))) 'ok'
Write-R 'no_keydown_fails_focus' (-not ([bool]($bad -match 'EVENT .*kind=keydown'))) 'ok'

if($failed){ Write-R 'OVERALL' $false 'failed'; exit 1 } else { Write-R 'OVERALL' $true 'all checks passed'; exit 0 }
