<#
.SYNOPSIS
    Runs a CMake build step and reports the compiler output as annotations.

.DESCRIPTION
    When a compilation fails, the useful information is in the compiler
    output.  This script runs the build, keeps the full output in a log file
    and, when the build fails, publishes the tail of that log as GitHub
    Actions error annotations.  Annotations are part of the check run, so
    they are visible without downloading the raw workflow log.

.PARAMETER BuildDir
    The CMake binary directory.

.PARAMETER Configuration
    "Release" or "Debug".

.PARAMETER Targets
    The CMake targets to build.

.PARAMETER LogPath
    Where to write the full build log.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [string]$Configuration = 'Release',
    [string[]]$Targets = @('IERebornBHO', 'IERebornBrowser'),
    [string]$LogPath = 'build/build.log',
    [int]$TailLines = 60
)

$ErrorActionPreference = 'Continue'

function Publish-Annotations([string]$Title, [string[]]$Lines) {
    if (-not $Lines -or $Lines.Count -eq 0) { return }
    $text = ($Lines -join "`n")
    # Annotations are single line; escape the line breaks.
    $text = $text.Replace('%', '%25').Replace("`r", '').Replace("`n", '%0A')
    if ($text.Length -gt 60000) { $text = $text.Substring($text.Length - 60000) }
    Write-Host "::error title=$Title::$text"
}

New-Item -ItemType Directory -Force (Split-Path -Parent $LogPath) -ErrorAction SilentlyContinue | Out-Null

Write-Host "==> cmake --build $BuildDir --config $Configuration --target $($Targets -join ' ')"
$output = & cmake --build $BuildDir --config $Configuration --target @Targets 2>&1
$exitCode = $LASTEXITCODE
$output | ForEach-Object { Write-Host $_ }
$output | Out-File -FilePath $LogPath -Encoding utf8

if ($exitCode -ne 0) {
    $text = @($output | ForEach-Object { [string]$_ })

    # Keep only the lines that describe an error; the linker emits hundreds
    # of harmless delay-load warnings that would hide the real problem.
    $errors = @($text | Where-Object {
        $_ -match '(?i)(error [A-Z]+\d+|fatal error|: error|error C\d+|error LNK\d+|error MSB\d+)'
    } | Select-Object -Unique)

    if ($errors.Count -eq 0) {
        # No recognisable error line: fall back to the tail of the log.
        $errors = @($text | Select-Object -Last $TailLines)
    } else {
        Write-Host "The build reported $($errors.Count) error line(s)."
    }

    Write-Host "The build failed with exit code $exitCode. The reported errors:"
    $errors | Select-Object -First 40 | ForEach-Object { Write-Host "  $_" }
    Publish-Annotations -Title "Compilation failed (exit $exitCode)" -Lines @($errors | Select-Object -First 40)
    exit $exitCode
}

Write-Host "The build succeeded."
exit 0
