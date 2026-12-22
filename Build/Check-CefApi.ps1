<#
.SYNOPSIS
    Verifies that the Chromium SDK the project builds against really declares
    the API surface the project uses.

.DESCRIPTION
    A Chromium upgrade can silently remove or rename an entry point.  This
    script reads the headers of the downloaded distribution and checks that

      * every header the project includes exists, and
      * every Chromium class and method the project calls is declared
        somewhere in the SDK.

    The location of a declaration is not checked, because the Chromium
    headers move declarations between files between releases.  What matters
    is that the API exists.

    It turns a "the build broke with a confusing compiler error" situation
    into a clear "the pinned Chromium revision does not provide X" message.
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

$headers = @(Get-ChildItem -Path $include -Recurse -Filter '*.h' -File)
Write-Host "Scanning $($headers.Count) Chromium headers"

# Index every header once, then look the symbols up in the index.
$index = @{}
foreach ($header in $headers) {
    $index[$header.FullName] = Get-Content $header.FullName -Raw
}

function Find-Symbol([string]$Symbol) {
    foreach ($entry in $index.GetEnumerator()) {
        if ($entry.Value -match [regex]::Escape($Symbol)) { return $entry.Key }
    }
    return $null
}

$missing = New-Object System.Collections.Generic.List[string]

# ---------------------------------------------------------------------------
# 1. The headers the project includes must exist.
# ---------------------------------------------------------------------------
$requiredHeaders = @(
    'include/cef_app.h',
    'include/cef_client.h',
    'include/cef_browser.h',
    'include/cef_frame.h',
    'include/cef_life_span_handler.h',
    'include/cef_load_handler.h',
    'include/cef_display_handler.h',
    'include/cef_download_handler.h',
    'include/cef_keyboard_handler.h',
    'include/cef_request_handler.h',
    'include/cef_command_line.h',
    'include/cef_version_info.h',
    'include/cef_sandbox_win.h',
    'include/base/cef_logging.h',
    'include/wrapper/cef_library_loader.h'
)
foreach ($relative in $requiredHeaders) {
    $path = Join-Path $CefRoot $relative
    if (Test-Path $path) {
        Write-Host "  [ok]   $relative"
    } else {
        $missing.Add("header '$relative' is missing")
    }
}

# ---------------------------------------------------------------------------
# 2. Every Chromium symbol the project calls must be declared somewhere.
# ---------------------------------------------------------------------------
$symbols = @(
    'CefApp',
    'CefBrowserProcessHandler',
    'CefClient',
    'CefBrowser',
    'CefFrame',
    'CefRequest',
    'CefDownloadItem',
    'CefDownloadItemCallback',
    'CefBeforeDownloadCallback',
    'CefSettings',
    'CefWindowInfo',
    'CefString',
    'CefMainArgs',
    'CefExecuteProcess',
    'CefInitialize',
    'CefRunMessageLoop',
    'CefShutdown',
    'CefScopedLibraryLoader',
    'OnAfterCreated',
    'OnBeforeClose',
    'OnLoadingStateChange',
    'OnLoadError',
    'OnTitleChange',
    'OnBeforeDownload',
    'OnDownloadUpdated',
    'OnPreKeyEvent',
    'OnBeforeBrowse',
    'SetAsChild',
    'SetAsPopup',
    'ExecuteJavaScript',
    'GetMainFrame',
    'GetWindowHandle',
    'WasResized',
    'SetZoomLevel',
    'SetFocus',
    'TryCloseBrowser',
    'CreateBrowserSync',
    'GetBrowserByIdentifier',
    'GetIdentifier',
    'ShowDevTools',
    'Print',
    'no_sandbox',
    'root_cache_path',
    'cache_path',
    'AppendSwitch',
    'AppendSwitchWithValue',
    'CEF_BOOTSTRAP_EXPORT',
    'LOGSEVERITY_WARNING',
    'CEF_API_VERSION_LAST'
)

# Some symbols were renamed between Chromium releases.  Each entry lists the
# accepted spellings; the check passes when at least one of them exists.
$symbolAlternatives = [ordered]@{
    'the sandbox information type' = @('cef_sandbox_win_t', 'CefScopedSandboxInfo', 'CefSandboxInfo')
}

foreach ($symbol in $symbols) {
    $found = Find-Symbol -Symbol $symbol
    if ($found) {
        $relative = $found.Substring($CefRoot.Length + 1).Replace('\', '/')
        Write-Host "  [ok]   $symbol -> $relative"
    } else {
        $missing.Add("the symbol '$symbol' is not declared anywhere in the Chromium SDK")
    }
}

foreach ($entry in $symbolAlternatives.GetEnumerator()) {
    $found = $null
    $matched = $null
    foreach ($candidate in $entry.Value) {
        $found = Find-Symbol -Symbol $candidate
        if ($found) { $matched = $candidate; break }
    }
    if ($found) {
        $relative = $found.Substring($CefRoot.Length + 1).Replace('\', '/')
        Write-Host "  [ok]   $($entry.Key) ($matched) -> $relative"
    } else {
        # Show what the header actually declares, so the next step is obvious.
        $detail = ''
        $sandboxHeader = Join-Path $CefRoot 'include/cef_sandbox_win.h'
        if (Test-Path $sandboxHeader) {
            $declarations = @(Get-Content $sandboxHeader |
                Where-Object { $_ -match '^\s*(class|struct|typedef|CefBootstrap|CEF_EXPORT)' } |
                Select-Object -First 12)
            if ($declarations.Count -gt 0) {
                $detail = ' | cef_sandbox_win.h declares: ' + ($declarations -join ' ~ ')
            }
        }
        $message = "$($entry.Key) is not declared anywhere in the Chromium SDK (looked for: $($entry.Value -join ', '))$detail"
        $missing.Add($message)
        Write-Host "::error title=Chromium API mismatch::$message"
    }
}

# ---------------------------------------------------------------------------
# 3. The runtime library and the bootstrap executable must exist.
# ---------------------------------------------------------------------------
$libcef = Get-ChildItem -Path $CefRoot -Recurse -Filter 'libcef.dll' -File -ErrorAction SilentlyContinue |
          Select-Object -First 1
if (-not $libcef) {
    $missing.Add("'libcef.dll' is missing from the distribution")
} else {
    Write-Host "  [ok]   libcef.dll -> $($libcef.FullName)"
    Write-Host "         version $($libcef.VersionInfo.FileVersion)"
}

$bootstrap = Get-ChildItem -Path $CefRoot -Recurse -Filter 'bootstrap.exe' -File -ErrorAction SilentlyContinue |
             Select-Object -First 1
if (-not $bootstrap) {
    $missing.Add("'bootstrap.exe' is missing from the distribution")
} else {
    Write-Host "  [ok]   bootstrap.exe -> $($bootstrap.FullName)"
}

if ($missing.Count -gt 0) {
    Write-Host "The pinned Chromium SDK does not provide the API the project uses:" -ForegroundColor Red
    $missing | ForEach-Object {
        Write-Host "  - $_"
        Write-Host "::error title=Chromium API mismatch::$_"
    }
    exit 1
}

Write-Host "Chromium API surface check passed ($($requiredHeaders.Count) headers, $($symbols.Count) symbols)."
exit 0
