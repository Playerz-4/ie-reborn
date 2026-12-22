<#
.SYNOPSIS
    Validates the IE Reborn source tree before a build.

.DESCRIPTION
    Checks that
      * the original Internet Explorer archive is byte for byte the one that
        was downloaded,
      * the expected project layout is present,
      * the Chromium revision pin is well formed,
      * no build output or downloaded distribution is tracked by git.

    Exits with a non zero code and a clear message when a check fails.
#>
[CmdletBinding()]
param(
    [string]$Root = (Split-Path -Parent $PSScriptRoot)
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$failures = New-Object System.Collections.Generic.List[string]

function Write-Ok([string]$Message) { Write-Host "  [ok]   $Message" }
function Write-Fail([string]$Message) {
    Write-Host "  [FAIL] $Message"
    Write-Host "::error title=Source tree validation failed::$Message"
    $failures.Add($Message)
}

Write-Host "Validating the IE Reborn source tree in $Root"

# ---------------------------------------------------------------------------
# 1. The original archive must be unchanged.
# ---------------------------------------------------------------------------
Write-Host "`nOriginal archive"
$archive = Join-Path $Root 'Original/ie11.zip'
$sums = Join-Path $Root 'Original/SHA256SUMS.txt'
if (-not (Test-Path $archive)) {
    Write-Fail "Original/ie11.zip is missing."
} elseif (-not (Test-Path $sums)) {
    Write-Fail "Original/SHA256SUMS.txt is missing."
} else {
    $expected = ((Get-Content $sums | Where-Object { $_ -match 'ie11\.zip' } | Select-Object -First 1) -split '\s+')[0]
    $actual = (Get-FileHash -Path $archive -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -eq $expected.ToLowerInvariant()) {
        Write-Ok "Original/ie11.zip is unchanged (SHA-256 $actual)."
    } else {
        Write-Fail "Original/ie11.zip was modified. Expected $expected, got $actual."
    }
}

# ---------------------------------------------------------------------------
# 2. The extracted copy must not be tracked by git.
# ---------------------------------------------------------------------------
Write-Host "`nRepository hygiene"
if (Get-Command git -ErrorAction SilentlyContinue) {
    $tracked = git -C $Root ls-files -- 'Original/ie11/*' 2>$null
    if ($LASTEXITCODE -eq 0 -and $tracked) {
        Write-Fail "The extracted original files are tracked by git; they must stay untracked."
    } else {
        Write-Ok "The extracted original files are not tracked by git."
    }

    $outputs = git -C $Root ls-files -- 'Development/build/*' 'artifact/*' 'Development/cef/full*' 2>$null
    if ($LASTEXITCODE -eq 0 -and $outputs) {
        Write-Fail "Build output is tracked by git: $($outputs -join ', ')"
    } else {
        Write-Ok "No build output is tracked by git."
    }
} else {
    Write-Host "  [skip] git is not available"
}

# ---------------------------------------------------------------------------
# 3. The project layout must be present.
# ---------------------------------------------------------------------------
Write-Host "`nProject layout"
$required = @(
    'CMakeLists.txt',
    'Development/CMakeLists.txt',
    'Development/App/CMakeLists.txt',
    'Development/App/ierb_app.cpp',
    'Development/App/ierb_engine.h',
    'Development/App/ierb_extensions.cpp',
    'Development/App/ierb_zip.cpp',
    'Development/Browser/ierb_cefengine.cpp',
    'Development/Documentation/ARCHITECTURE.md',
    'Development/Chromium/CMakeLists.txt',
    'Development/Chromium/chromium-version.json',
    'Development/Profiles/CMakeLists.txt',
    'Development/Downloads/CMakeLists.txt',
    'Development/DevTools/CMakeLists.txt',
    'Development/AddIn',
    'Development/App',
    'Development/Browser',
    'Development/Common',
    'Development/Interface',
    'Development/Extensions',
    'Tests/CMakeLists.txt',
    'Tests/unit/ierb_test.h',
    'Tests/unit/test_app.cpp',
    'Tests/unit/test_extensions.cpp',
    'Build/Get-CefDistribution.ps1'
)
foreach ($relative in $required) {
    $path = Join-Path $Root $relative
    if (Test-Path $path) {
        Write-Ok $relative
    } else {
        Write-Fail "$relative is missing."
    }
}

# ---------------------------------------------------------------------------
# 4. The Chromium pin must be well formed.
# ---------------------------------------------------------------------------
Write-Host "`nChromium pin"
$pinPath = Join-Path $Root 'Development/Chromium/chromium-version.json'
if (Test-Path $pinPath) {
    try {
        $pin = Get-Content $pinPath -Raw | ConvertFrom-Json
        if (-not $pin.cef_version) {
            Write-Fail 'chromium-version.json does not define cef_version.'
        } else {
            Write-Ok "Pinned CEF version: $($pin.cef_version)"
        }
        if (-not $pin.chromium_version) {
            Write-Fail 'chromium-version.json does not define chromium_version.'
        } else {
            Write-Ok "Pinned Chromium version: $($pin.chromium_version)"
        }
    } catch {
        Write-Fail "chromium-version.json is not valid JSON: $_"
    }
}

# ---------------------------------------------------------------------------
# 5. Every source file must be listed in a CMakeLists.txt.
# ---------------------------------------------------------------------------
Write-Host "`nSource registration"
$devRoot = Join-Path $Root 'Development'
$unregistered = @()
Get-ChildItem -Path $devRoot -Recurse -Include '*.cpp' -File |
    Where-Object { $_.FullName -notmatch 'Rejected-WebView2' } |
    ForEach-Object {
        # A source file is registered either by the CMakeLists.txt next to it
        # (the portable libraries) or by Development/CMakeLists.txt (the
        # browser components).  Both refer to the file by name.
        $relative = $_.FullName.Substring($devRoot.Length + 1).Replace('\', '/')
        $own = Join-Path $_.DirectoryName 'CMakeLists.txt'
        $candidates = @()
        if (Test-Path $own) { $candidates += $own }
        $candidates += (Join-Path $devRoot 'CMakeLists.txt')

        $found = $false
        foreach ($candidate in $candidates) {
            $text = Get-Content $candidate -Raw
            if ($text -match [regex]::Escape($_.Name)) { $found = $true; break }
        }
        if (-not $found) {
            $unregistered += "$relative (not listed in any CMakeLists.txt)"
        }
    }
if ($unregistered.Count -gt 0) {
    Write-Fail "Source files are not registered in the build: $($unregistered -join ', ')"
} else {
    Write-Ok 'Every development source file is registered in the build.'
}

Write-Host ""
if ($failures.Count -gt 0) {
    Write-Host "Source tree validation FAILED with $($failures.Count) problem(s):"
    $failures | ForEach-Object { Write-Host "  - $_" }
    exit 1
}
Write-Host "Source tree validation PASSED"
exit 0
