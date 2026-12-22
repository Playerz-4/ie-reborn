<#
.SYNOPSIS
    Downloads, verifies and extracts the pinned Chromium (CEF) distribution.

.DESCRIPTION
    The archive name and its checksum are resolved from the official CEF
    index (https://cef-builds.spotifycdn.com/index.json) instead of being
    guessed.  The downloaded archive is verified against the published SHA-1
    and size before it is unpacked, and the unpacked tree is checked for the
    files the build needs.  A mismatching or truncated archive is a hard
    error: nothing unverified is ever installed into the build tree.

    The result is cached under the runner cache directory so that repeated
    builds do not re-download the ~250 MB archive.

.PARAMETER Version
    The pinned CEF version, for example
    "156.0.35+gee5e2fa+chromium-156.0.8078.149".

.PARAMETER Platform
    "windows64" or "windows32".

.PARAMETER Destination
    Directory the distribution is extracted into.

.PARAMETER CachePath
    Directory used to cache the downloaded archives.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Version,
    [Parameter(Mandatory = $true)][string]$Platform,
    [Parameter(Mandatory = $true)][string]$Destination,
    [string]$CachePath = (Join-Path $env:RUNNER_TEMP 'ierb-cef-cache'),
    [string]$IndexUrl = 'https://cef-builds.spotifycdn.com/index.json',
    [string]$Distribution = 'standard'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Write-Step([string]$Message) {
    Write-Host "==> $Message"
}

function Resolve-CefArchive {
    param(
        [string]$IndexUrl,
        [string]$Platform,
        [string]$Version,
        [string]$Distribution
    )

    Write-Step "Fetching the CEF index ($Platform / $Version)"
    $indexPath = Join-Path $env:RUNNER_TEMP 'cef-index.json'
    Invoke-WebRequest -Uri $IndexUrl -OutFile $indexPath -UseBasicParsing
    $index = Get-Content $indexPath -Raw | ConvertFrom-Json

    if (-not $index.PSObject.Properties.Name.Contains($Platform)) {
        throw "The CEF index does not contain the platform '$Platform'."
    }

    $entry = $index.$Platform.versions | Where-Object { $_.cef_version -eq $Version } |
        Select-Object -First 1
    if (-not $entry) {
        $available = ($index.$Platform.versions | Select-Object -ExpandProperty cef_version) -join ', '
        throw "CEF version '$Version' is not available for '$Platform'. Available: $available"
    }

    $file = $entry.files | Where-Object { $_.type -eq $Distribution } | Select-Object -First 1
    if (-not $file) {
        $types = ($entry.files | Select-Object -ExpandProperty type) -join ', '
        throw "The '$Distribution' distribution is not published for '$Version'. Available: $types"
    }

    return [pscustomobject]@{
        Name       = $file.name
        Size       = $file.size
        Sha1       = $file.sha1
        CefVersion = $entry.cef_version
        Chromium   = $entry.chromium_version
    }
}

function Test-Archive([string]$Path, $File) {
    if (-not (Test-Path $Path)) { throw "The downloaded archive '$Path' is missing." }

    $length = (Get-Item $Path).Length
    if ($File.Size -and $length -ne $File.Size) {
        throw "Archive size mismatch: expected $($File.Size) bytes, got $length bytes."
    }

    if ($File.Sha1) {
        $actual = (Get-FileHash -Path $Path -Algorithm SHA1).Hash.ToLowerInvariant()
        $expected = $File.Sha1.ToLowerInvariant()
        if ($actual -ne $expected) {
            throw "Archive checksum mismatch: expected SHA1 $expected, got $actual."
        }
        Write-Step "Checksum verified (SHA1 $actual)"
    } else {
        Write-Warning "The CEF index did not publish a SHA-1 for this archive."
    }
}

function Test-Distribution([string]$Root) {
    $required = @(
        'cmake/cef_macros.cmake',
        'include/cef_app.h',
        'include/cef_client.h',
        'libcef_dll_wrapper/CMakeLists.txt'
    )
    foreach ($relative in $required) {
        $path = Join-Path $Root $relative
        if (-not (Test-Path $path)) {
            throw "The extracted CEF distribution is incomplete: '$relative' is missing."
        }
    }

    $bootstrap = Join-Path $Root 'Release/bootstrap.exe'
    if (-not (Test-Path $bootstrap)) {
        $bootstrap = Join-Path $Root 'Debug/bootstrap.exe'
    }
    if (-not (Test-Path $bootstrap)) {
        throw "The extracted CEF distribution does not contain 'bootstrap.exe'."
    }

    $libcef = Join-Path $Root 'Release/libcef.dll'
    if (-not (Test-Path $libcef)) {
        $libcef = Join-Path $Root 'Debug/libcef.dll'
    }
    if (-not (Test-Path $libcef)) {
        throw "The extracted CEF distribution does not contain 'libcef.dll'."
    }
}

Write-Step "Resolving the pinned Chromium distribution"
$file = Resolve-CefArchive -IndexUrl $IndexUrl -Platform $Platform -Version $Version -Distribution $Distribution
Write-Host "    archive   : $($file.Name)"
Write-Host "    cef       : $($file.CefVersion)"
Write-Host "    chromium  : $($file.Chromium)"

New-Item -ItemType Directory -Force $CachePath | Out-Null
New-Item -ItemType Directory -Force $Destination | Out-Null

$archivePath = Join-Path $CachePath $file.Name
if (Test-Path $archivePath) {
    Write-Step "Using the cached archive $archivePath"
    Test-Archive -Path $archivePath -File $file
} else {
    $url = "https://cef-builds.spotifycdn.com/$($file.Name)"
    Write-Step "Downloading $url"
    Invoke-WebRequest -Uri $url -OutFile $archivePath -UseBasicParsing
    Test-Archive -Path $archivePath -File $file
}

Write-Step "Extracting into $Destination"
$work = Join-Path $env:RUNNER_TEMP ("cef-extract-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force $work | Out-Null
try {
    & 7z x $archivePath "-o$work" -y | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "7-Zip failed to extract '$($file.Name)'." }

    # The archive contains a single top level directory; move its contents.
    $top = Get-ChildItem -Path $work -Directory | Select-Object -First 1
    if (-not $top) { throw "The extracted archive is empty." }

    Get-ChildItem -Path $top.FullName -Force | ForEach-Object {
        Move-Item -Path $_.FullName -Destination $Destination -Force
    }

    Test-Distribution -Root $Destination
} finally {
    Remove-Item -Path $work -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Step "Chromium distribution ready at $Destination"
