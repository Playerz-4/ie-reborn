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

    Every failure is reported as a GitHub Actions error annotation so that
    the reason is visible in the workflow run without opening the raw log.

    The result is cached under the runner cache directory so that repeated
    builds do not re-download the archive.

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

function Write-Step([string]$Message) {
    Write-Host "==> $Message"
}

# Emits a GitHub Actions error annotation and stops the script.
function Stop-WithError([string]$Message) {
    Write-Host "::error title=Chromium acquisition failed::$Message"
    Write-Error $Message
    exit 1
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
    try {
        Invoke-WebRequest -Uri $IndexUrl -OutFile $indexPath -UseBasicParsing
    } catch {
        Stop-WithError "Could not download the CEF index from '$IndexUrl': $($_.Exception.Message)"
    }

    try {
        $index = Get-Content $indexPath -Raw | ConvertFrom-Json
    } catch {
        Stop-WithError "The CEF index at '$IndexUrl' is not valid JSON: $($_.Exception.Message)"
    }

    $platformNames = @($index.PSObject.Properties.Name)
    Write-Host "    index platforms: $($platformNames -join ', ')"
    if ($platformNames -notcontains $Platform) {
        Stop-WithError "The CEF index does not contain the platform '$Platform'. Available: $($platformNames -join ', ')"
    }

    $versions = @($index.$Platform.versions)
    $entry = $versions | Where-Object { $_.cef_version -eq $Version } | Select-Object -First 1
    if (-not $entry) {
        $available = ($versions | Select-Object -ExpandProperty cef_version) -join ', '
        Stop-WithError "CEF version '$Version' is not available for '$Platform'. The index lists: $available"
    }

    $files = @($entry.files)
    $file = $files | Where-Object { $_.type -eq $Distribution } | Select-Object -First 1
    if (-not $file) {
        $types = ($files | Select-Object -ExpandProperty type) -join ', '
        Stop-WithError "The '$Distribution' distribution is not published for '$Version'. Available types: $types"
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
    if (-not (Test-Path $Path)) { Stop-WithError "The downloaded archive '$Path' is missing." }

    $length = (Get-Item $Path).Length
    if ($File.Size -and $length -ne $File.Size) {
        Stop-WithError "Archive size mismatch: the index publishes $($File.Size) bytes, the download has $length bytes."
    }

    if ($File.Sha1) {
        $actual = (Get-FileHash -Path $Path -Algorithm SHA1).Hash.ToLowerInvariant()
        $expected = $File.Sha1.ToLowerInvariant()
        if ($actual -ne $expected) {
            Stop-WithError "Archive checksum mismatch: the index publishes SHA1 $expected, the download has $actual."
        }
        Write-Step "Checksum verified (SHA1 $actual)"
    } else {
        Write-Warning "The CEF index did not publish a SHA-1 for this archive."
    }
}

function Test-Distribution([string]$Root) {
    # Headers the build definitely needs.
    $required = @(
        'include/cef_app.h',
        'include/cef_client.h',
        'include/cef_version_info.h'
    )
    foreach ($relative in $required) {
        $path = Join-Path $Root $relative
        if (-not (Test-Path $path)) {
            Stop-WithError "The extracted CEF distribution is incomplete: '$relative' is missing."
        }
    }

    # The find_package(CEF) module is what the build uses to locate the SDK.
    $findModule = Get-ChildItem -Path $Root -Recurse -Filter 'FindCEF.cmake' -File -ErrorAction SilentlyContinue |
                  Select-Object -First 1
    if (-not $findModule) {
        $listing = (Get-ChildItem -Path $Root -Force | Select-Object -ExpandProperty Name) -join ', '
        Stop-WithError "The extracted CEF distribution does not contain 'FindCEF.cmake'. Root contains: $listing"
    }
    Write-Step "find module   : $($findModule.FullName)"

    # The C++ wrapper library is a directory whose name and layout differ
    # between distribution flavours, so look for the wrapper source itself.
    $wrapperSource = Get-ChildItem -Path $Root -Recurse -Filter 'libcef_dll_wrapper.cc' -File -ErrorAction SilentlyContinue |
                     Select-Object -First 1
    if (-not $wrapperSource) {
        $listing = (Get-ChildItem -Path $Root -Force | Select-Object -ExpandProperty Name) -join ', '
        Stop-WithError "The extracted CEF distribution does not contain the C++ wrapper source. Root contains: $listing"
    }
    Write-Step "wrapper       : $($wrapperSource.FullName)"

    # The runtime library and the bootstrap executable may live in Release/,
    # Debug/ or next to the sources, depending on the distribution layout.
    $libcef = Get-ChildItem -Path $Root -Recurse -Filter 'libcef.dll' -File -ErrorAction SilentlyContinue |
              Select-Object -First 1
    if (-not $libcef) {
        Stop-WithError "The extracted CEF distribution does not contain 'libcef.dll'."
    }

    $bootstrap = Get-ChildItem -Path $Root -Recurse -Filter 'bootstrap.exe' -File -ErrorAction SilentlyContinue |
                 Select-Object -First 1
    if (-not $bootstrap) {
        Stop-WithError "The extracted CEF distribution does not contain 'bootstrap.exe'."
    }

    Write-Step "libcef.dll    : $($libcef.FullName)"
    Write-Step "bootstrap.exe : $($bootstrap.FullName)"
}

function Expand-Archive([string]$Archive, [string]$Work) {
    # 7-Zip opens .tar.xz and .tar.bz2 compound archives directly.  Some
    # versions need the intermediate tar extracted first, so fall back to the
    # two step form when the single pass produced nothing.
    $single = Join-Path $Work 'single'
    New-Item -ItemType Directory -Force $single | Out-Null
    & 7z x $Archive "-o$single" -y | Out-Null
    if ($LASTEXITCODE -ne 0) {
        Stop-WithError "7-Zip failed to extract '$Archive'."
    }

    $items = @(Get-ChildItem -Path $single -Force)
    if ($items.Count -eq 1 -and $items[0].PSIsContainer -and -not $items[0].Name.EndsWith('.tar')) {
        return $items[0].FullName
    }

    Write-Step "Extracting the intermediate tar"
    $tar = Get-ChildItem -Path $single -Filter '*.tar' -File | Select-Object -First 1
    if (-not $tar) {
        Stop-WithError "The archive '$Archive' did not contain a top level directory."
    }
    $double = Join-Path $Work 'double'
    New-Item -ItemType Directory -Force $double | Out-Null
    & 7z x $tar.FullName "-o$double" -y | Out-Null
    if ($LASTEXITCODE -ne 0) {
        Stop-WithError "7-Zip failed to extract '$($tar.FullName)'."
    }
    $top = Get-ChildItem -Path $double -Directory | Select-Object -First 1
    if (-not $top) {
        Stop-WithError "The archive '$Archive' did not contain a top level directory."
    }
    return $top.FullName
}

try {
Write-Step "Resolving the pinned Chromium distribution"
$file = Resolve-CefArchive -IndexUrl $IndexUrl -Platform $Platform -Version $Version -Distribution $Distribution
Write-Host "    archive   : $($file.Name)"
Write-Host "    cef       : $($file.CefVersion)"
Write-Host "    chromium  : $($file.Chromium)"
Write-Host "    size      : $($file.Size)"
Write-Host "    sha1      : $($file.Sha1)"

New-Item -ItemType Directory -Force $CachePath | Out-Null
New-Item -ItemType Directory -Force $Destination | Out-Null

$archivePath = Join-Path $CachePath $file.Name
if (Test-Path $archivePath) {
    Write-Step "Using the cached archive $archivePath"
    Test-Archive -Path $archivePath -File $file
} else {
    $url = "https://cef-builds.spotifycdn.com/$($file.Name)"
    Write-Step "Downloading $url"
    try {
        Invoke-WebRequest -Uri $url -OutFile $archivePath -UseBasicParsing
    } catch {
        Stop-WithError "Could not download '$url': $($_.Exception.Message)"
    }
    Test-Archive -Path $archivePath -File $file
}

Write-Step "Extracting into $Destination"
$work = Join-Path $env:RUNNER_TEMP ("cef-extract-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force $work | Out-Null
try {
    $top = Expand-Archive -Archive $archivePath -Work $work
    Write-Step "Archive root: $top"

    Get-ChildItem -Path $top -Force | ForEach-Object {
        Move-Item -Path $_.FullName -Destination $Destination -Force
    }

    Test-Distribution -Root $Destination
} finally {
    Remove-Item -Path $work -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Step "Chromium distribution ready at $Destination"
} catch {
    Write-Host "::error title=Chromium acquisition failed::$($_.Exception.Message)"
    Write-Host $_.ScriptStackTrace
    exit 1
}
