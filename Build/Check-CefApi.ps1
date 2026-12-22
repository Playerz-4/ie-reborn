<#
.SYNOPSIS
    Verifies that the Chromium SDK the project builds against really declares
    the API surface the project uses.

.DESCRIPTION
    A CEF upgrade can silently remove or rename an entry point.  This script
    reads the headers of the downloaded distribution and checks that every
    Chromium class and method the browser code calls is present.  It turns a
    "the build broke with a confusing compiler error" situation into a clear
    "the pinned Chromium revision does not provide X" message.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$CefRoot
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if (-not (Test-Path $CefRoot)) {
    Write-Host "::error title=Chromium API check failed::The Chromium distribution '$CefRoot' does not exist."
    throw "The Chromium distribution '$CefRoot' does not exist."
}

$include = Join-Path $CefRoot 'include'
if (-not (Test-Path $include)) {
    Write-Host "::error title=Chromium API check failed::The Chromium distribution '$CefRoot' does not contain an 'include' directory."
    throw "The Chromium distribution '$CefRoot' does not contain an 'include' directory."
}

# Each entry is "header relative to include" -> "symbols that must appear".
$checks = [ordered]@{
    'cef_app.h'                     = @('class CefApp', 'CefBrowserProcessHandler')
    'cef_client.h'                  = @('class CefClient')
    'cef_browser.h'                 = @('class CefBrowser')
    'cef_frame.h'                   = @('class CefFrame')
    'cef_life_span_handler.h'       = @('OnAfterCreated', 'OnBeforeClose')
    'cef_load_handler.h'            = @('OnLoadingStateChange', 'OnLoadError', 'OnTitleChange')
    'cef_display_handler.h'         = @('class CefDisplayHandler')
    'cef_download_handler.h'        = @('OnBeforeDownload', 'OnDownloadUpdated', 'CefDownloadItemCallback')
    'cef_keyboard_handler.h'        = @('OnPreKeyEvent')
    'cef_request_handler.h'         = @('OnBeforeBrowse')
    'cef_window_info.h'             = @('SetAsChild')
    'cef_settings.h'                = @('root_cache_path', 'cache_path', 'no_sandbox')
    'cef_command_line.h'            = @('AppendSwitch', 'AppendSwitchWithValue')
    'cef_version_info.h'            = @('CEF_VERSION')
    'cef_sandbox_win.h'             = @('cef_sandbox_win_t')
    'wrapper/cef_library_loader.h'  = @('CefScopedLibraryLoader')
    'base/cef_logging.h'            = @('LOGSEVERITY_WARNING')
}

$missing = New-Object System.Collections.Generic.List[string]

foreach ($header in $checks.Keys) {
    $path = Join-Path $include $header
    if (-not (Test-Path $path)) {
        $missing.Add("header '$header' is missing")
        continue
    }
    $text = Get-Content $path -Raw
    foreach ($symbol in $checks[$header]) {
        if ($text -notmatch [regex]::Escape($symbol)) {
            $missing.Add("'$symbol' is not declared in '$header'")
        }
    }
}

# The bootstrap executable and the runtime library must exist as well.
foreach ($binary in @('Release/bootstrap.exe', 'Debug/bootstrap.exe')) {
    if (Test-Path (Join-Path $CefRoot $binary)) { break }
}
if (-not (Test-Path (Join-Path $CefRoot 'Release/bootstrap.exe')) -and
    -not (Test-Path (Join-Path $CefRoot 'Debug/bootstrap.exe'))) {
    $missing.Add("'bootstrap.exe' is missing from the distribution")
}

if ($missing.Count -gt 0) {
    Write-Host "The pinned Chromium SDK does not provide the API the project uses:" -ForegroundColor Red
    $missing | ForEach-Object {
        Write-Host "  - $_"
        Write-Host "::error title=Chromium API mismatch::$_"
    }
    exit 1
}

Write-Host "Chromium API surface check passed ($($checks.Count) headers verified)."
exit 0
