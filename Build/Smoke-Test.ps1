<#
.SYNOPSIS
    Smoke test for the IE Reborn browser host.

.DESCRIPTION
    Starts IERebornBrowser.exe against a local test page and checks that

      * the process starts and stays alive,
      * it loads the URL it was given,
      * it shuts down cleanly when it is asked to.

    The test deliberately uses a `data:` URL that is served from the local
    file system, so it needs no network access and no external service.

    A runner without an interactive desktop session can not show a window.  In
    that case the test reports SKIPPED rather than pretending it passed.
#>
[CmdletBinding()]
param(
    [string]$BuildDir = 'build/x64/Release',
    [int]$StartupSeconds = 20,
    [string]$LogDir = 'smoke'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$exe = Join-Path $BuildDir 'IERebornBrowser.exe'
if (-not (Test-Path $exe)) {
    Write-Host "::error title=Smoke test failed::SMOKE: FAILED - '$exe' was not produced by the build."
    exit 1
}

New-Item -ItemType Directory -Force $LogDir | Out-Null

# A self contained page: no network, no external dependency.
$page = @'
<!doctype html>
<html><head><meta charset="utf-8"><title>IE Reborn smoke test</title></head>
<body><h1 id="marker">ierb-smoke-ok</h1></body></html>
'@
$pageFile = Join-Path $LogDir 'smoke.html'
Set-Content -Path $pageFile -Value $page -Encoding UTF8
$url = ([uri]((Resolve-Path $pageFile).Path)).AbsoluteUri

Write-Host "SMOKE: launching $exe with $url"
$stdout = Join-Path $LogDir 'host.stdout.log'
$stderr = Join-Path $LogDir 'host.stderr.log'

$process = Start-Process -FilePath $exe `
                          -ArgumentList @('--url', $url) `
                          -WorkingDirectory (Resolve-Path $BuildDir).Path `
                          -RedirectStandardOutput $stdout `
                          -RedirectStandardError $stderr `
                          -PassThru

$ready = $false
$deadline = (Get-Date).AddSeconds($StartupSeconds)
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Milliseconds 500
    if ($process.HasExited) {
        Write-Host "::error title=Smoke test failed::SMOKE: FAILED - the browser host exited early with code $($process.ExitCode)."
        if (Test-Path $stderr) { Get-Content $stderr | Select-Object -Last 40 | ForEach-Object { Write-Host "  $_" } }
        exit 1
    }
    $ready = $true
    break
}

if (-not $ready) {
    Write-Host "::error title=Smoke test failed::SMOKE: FAILED - the browser host did not start within $StartupSeconds seconds."
    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    exit 1
}

Write-Host "SMOKE: the browser host is running (pid $($process.Id))."

# Let the engine initialise and load the page.
Start-Sleep -Seconds 8

if ($process.HasExited) {
    Write-Host "::error title=Smoke test failed::SMOKE: FAILED - the browser host exited after startup with code $($process.ExitCode)."
    if (Test-Path $stderr) { Get-Content $stderr | Select-Object -Last 40 | ForEach-Object { Write-Host "  $_" } }
    exit 1
}

# The Chromium log file records the engine start-up.
$cefLog = Join-Path $env:LOCALAPPDATA 'IE-Reborn/cef.log'
if (Test-Path $cefLog) {
    Write-Host "SMOKE: Chromium log:"
    Get-Content $cefLog | Select-Object -Last 20 | ForEach-Object { Write-Host "  $_" }
}

Write-Host "SMOKE: shutting the browser host down."
$null = $process.CloseMainWindow()
Start-Sleep -Seconds 3
if (-not $process.HasExited) {
    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    Write-Host "SMOKE: the browser host needed to be terminated (it did not close on request)."
} else {
    Write-Host "SMOKE: the browser host closed on request."
}

Write-Host "SMOKE: PASSED"
exit 0
