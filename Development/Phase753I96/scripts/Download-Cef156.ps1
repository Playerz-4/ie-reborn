[CmdletBinding()]
param(
  [Parameter(Mandatory=$true)][string]$Url,
  [Parameter(Mandatory=$true)][string]$ArchivePath,
  [Parameter(Mandatory=$true)][string]$ExpectedSha256,
  [int]$MaxAttempts = 4,
  [int]$TimeoutSec = 900
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ExpectedSha256 = $ExpectedSha256.ToUpperInvariant()
$archiveDir = Split-Path -Parent $ArchivePath
if ($archiveDir) { New-Item -ItemType Directory -Force -Path $archiveDir | Out-Null }
$partial = "$ArchivePath.partial"

function Write-Diag([hashtable]$h) {
  $h['timestamp_utc'] = (Get-Date).ToUniversalTime().ToString('o')
  $line = ($h.GetEnumerator() | Sort-Object Name | ForEach-Object { "{0}={1}" -f $_.Key, $_.Value }) -join ' '
  Write-Host "CEF_DOWNLOAD_DIAG $line"
}

function Get-Sha256([string]$Path) {
  if (-not (Test-Path -LiteralPath $Path)) { return '' }
  return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToUpperInvariant()
}

function Test-Archive([string]$Path) {
  if (-not (Test-Path -LiteralPath $Path)) { return $false }
  $hash = Get-Sha256 $Path
  $size = (Get-Item -LiteralPath $Path).Length
  if ($hash -ne $ExpectedSha256) {
    Write-Diag @{ phase='verify'; outcome='sha256_mismatch'; path=$Path; expected_sha256=$ExpectedSha256; actual_sha256=$hash; size_bytes=$size }
    return $false
  }
  Write-Diag @{ phase='verify'; outcome='sha256_ok'; path=$Path; sha256=$hash; size_bytes=$size }
  return $true
}

# Cache/previous file reuse: only after hash verification.
if (Test-Archive $ArchivePath) {
  Write-Diag @{ phase='cache'; outcome='hit_verified'; archive=$ArchivePath }
  exit 0
}
if (Test-Path -LiteralPath $ArchivePath) {
  Write-Diag @{ phase='cache'; outcome='existing_bad_hash_removed'; archive=$ArchivePath }
  Remove-Item -Force -LiteralPath $ArchivePath
}

$uri = [Uri]$Url
Write-Diag @{ phase='start'; url_host=$uri.Host; url_path=$uri.AbsolutePath; archive=$ArchivePath; expected_sha256=$ExpectedSha256 }

for ($attempt = 1; $attempt -le $MaxAttempts; $attempt++) {
  $started = Get-Date
  $existing = 0
  if (Test-Path -LiteralPath $partial) { $existing = (Get-Item -LiteralPath $partial).Length }
  $resumeOffset = [int64]$existing
  $status = ''
  $contentLength = ''
  $bytesReceived = [int64]0
  $http = $null
  $response = $null
  $inStream = $null
  $outStream = $null
  $req = $null
  try {
    $handler = [System.Net.Http.HttpClientHandler]::new()
    $handler.AllowAutoRedirect = $true
    $http = [System.Net.Http.HttpClient]::new($handler)
    $http.Timeout = [TimeSpan]::FromSeconds($TimeoutSec)
    $req = [System.Net.Http.HttpRequestMessage]::new([System.Net.Http.HttpMethod]::Get, $uri)
    $req.Headers.TryAddWithoutValidation('User-Agent', 'ie-reborn-cef-downloader/1.0') | Out-Null
    if ($resumeOffset -gt 0) {
      $req.Headers.Range = [System.Net.Http.Headers.RangeHeaderValue]::new($resumeOffset, $null)
      Write-Diag @{ phase='download'; attempt=$attempt; mode='resume'; resume_offset_bytes=$resumeOffset }
    } else {
      Write-Diag @{ phase='download'; attempt=$attempt; mode='fresh'; resume_offset_bytes=0 }
    }

    $response = $http.Send($req, [System.Net.Http.HttpCompletionOption]::ResponseHeadersRead)
    $status = [int]$response.StatusCode
    $contentLength = if ($null -ne $response.Content.Headers.ContentLength) { [string]$response.Content.Headers.ContentLength } else { '' }
    $contentRange = if ($null -ne $response.Content.Headers.ContentRange) { [string]$response.Content.Headers.ContentRange } else { '' }
    Write-Diag @{ phase='response'; attempt=$attempt; http_status=$status; content_length=$contentLength; content_range=$contentRange }

    $mode = [System.IO.FileMode]::Create
    $startOffset = [int64]0
    if ($status -eq 206 -and $resumeOffset -gt 0) {
      $cr = $response.Content.Headers.ContentRange
      if ($null -ne $cr -and $cr.HasRange -and $cr.From -eq $resumeOffset) {
        $mode = [System.IO.FileMode]::Append
        $startOffset = $resumeOffset
        Write-Diag @{ phase='resume'; outcome='accepted'; from=$cr.From; to=$cr.To; length=$cr.Length }
      } else {
        Write-Diag @{ phase='resume'; outcome='invalid_content_range_restart'; expected_from=$resumeOffset; actual=$contentRange }
        $response.Dispose(); $req.Dispose(); $http.Dispose()
        Remove-Item -Force -LiteralPath $partial -ErrorAction SilentlyContinue
        throw "Invalid Content-Range for resume"
      }
    } elseif ($status -eq 200) {
      if ($resumeOffset -gt 0) { Write-Diag @{ phase='resume'; outcome='server_ignored_range_restart'; resume_offset_bytes=$resumeOffset } }
      $mode = [System.IO.FileMode]::Create
      $startOffset = 0
    } else {
      throw "Unexpected HTTP status $status"
    }

    $inStream = $response.Content.ReadAsStream()
    $outStream = [System.IO.File]::Open($partial, $mode, [System.IO.FileAccess]::Write, [System.IO.FileShare]::None)
    $buffer = New-Object byte[] (1048576)
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $lastReport = [System.Diagnostics.Stopwatch]::StartNew()
    while (($read = $inStream.Read($buffer, 0, $buffer.Length)) -gt 0) {
      $outStream.Write($buffer, 0, $read)
      $bytesReceived += $read
      if ($lastReport.Elapsed.TotalSeconds -ge 10) {
        $total = $startOffset + $bytesReceived
        $mbps = if ($sw.Elapsed.TotalSeconds -gt 0) { [math]::Round(($bytesReceived / 1MB) / $sw.Elapsed.TotalSeconds, 2) } else { 0 }
        Write-Diag @{ phase='progress'; attempt=$attempt; bytes_received_this_attempt=$bytesReceived; total_bytes=$total; mb_per_sec=$mbps }
        $lastReport.Restart()
      }
    }
    $outStream.Flush($true)
    $outStream.Dispose(); $outStream = $null
    $inStream.Dispose(); $inStream = $null
    $response.Dispose(); $response = $null
    $req.Dispose(); $req = $null
    $http.Dispose(); $http = $null

    $totalBytes = (Get-Item -LiteralPath $partial).Length
    $elapsed = (Get-Date) - $started
    $avgMbps = if ($elapsed.TotalSeconds -gt 0) { [math]::Round(($bytesReceived / 1MB) / $elapsed.TotalSeconds, 2) } else { 0 }
    Write-Diag @{ phase='download_complete'; attempt=$attempt; http_status=$status; bytes_received_this_attempt=$bytesReceived; total_bytes=$totalBytes; elapsed_sec=[math]::Round($elapsed.TotalSeconds,2); avg_mb_per_sec=$avgMbps }

    if ($totalBytes -le 0) { throw 'Downloaded file is empty' }
    if ($status -eq 200 -and $contentLength -ne '') {
      $expectedLen = [int64]$contentLength
      if ($totalBytes -ne $expectedLen) {
        Remove-Item -Force -LiteralPath $partial -ErrorAction SilentlyContinue
        throw "Size mismatch: expected $expectedLen got $totalBytes"
      }
    }

    $actualHash = Get-Sha256 $partial
    Write-Diag @{ phase='sha256'; attempt=$attempt; actual_sha256=$actualHash; expected_sha256=$ExpectedSha256 }
    if ($actualHash -ne $ExpectedSha256) {
      Remove-Item -Force -LiteralPath $partial -ErrorAction SilentlyContinue
      throw "SHA256 mismatch: expected $ExpectedSha256 got $actualHash"
    }

    Move-Item -Force -LiteralPath $partial -Destination $ArchivePath
    Write-Diag @{ phase='done'; outcome='verified'; archive=$ArchivePath; sha256=$actualHash; size_bytes=(Get-Item $ArchivePath).Length; attempts=$attempt }
    exit 0
  } catch {
    $elapsed = (Get-Date) - $started
    $total = if (Test-Path -LiteralPath $partial) { (Get-Item -LiteralPath $partial).Length } else { 0 }
    Write-Diag @{ phase='error'; attempt=$attempt; message=$($_.Exception.Message); elapsed_sec=[math]::Round($elapsed.TotalSeconds,2); partial_bytes=$total; http_status=$status }
    if ($outStream) { try { $outStream.Dispose() } catch {} }
    if ($inStream) { try { $inStream.Dispose() } catch {} }
    if ($response) { try { $response.Dispose() } catch {} }
    if ($req) { try { $req.Dispose() } catch {} }
    if ($http) { try { $http.Dispose() } catch {} }
    # keep partial for possible resume on network failure; remove on integrity mismatch handled above
    if ($attempt -lt $MaxAttempts) {
      $backoff = [Math]::Min(30, [int][Math]::Pow(2, $attempt))
      Write-Diag @{ phase='retry'; next_attempt=($attempt + 1); backoff_sec=$backoff }
      Start-Sleep -Seconds $backoff
    }
  }
}

Remove-Item -Force -LiteralPath $partial -ErrorAction SilentlyContinue
throw "CEF 156 download failed after $MaxAttempts attempts"
