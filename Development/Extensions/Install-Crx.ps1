[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Path,
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem

$full = (Resolve-Path $Path).Path
$bytes = [System.IO.File]::ReadAllBytes($full)
if ($bytes.Length -lt 12 -or $bytes.Length -gt 104857600) { throw 'Invalid or oversized CRX package.' }
$magic = [System.Text.Encoding]::ASCII.GetString($bytes, 0, 4)
if ($magic -ne 'Cr24') { throw 'Not a CRX package (missing Cr24 magic).' }

$version = [System.BitConverter]::ToUInt32($bytes, 4)
$offset = 0
if ($version -eq 2) {
    if ($bytes.Length -lt 16) { throw 'Truncated CRX2 header.' }
    $keyLength = [System.BitConverter]::ToUInt32($bytes, 8)
    $sigLength = [System.BitConverter]::ToUInt32($bytes, 12)
    $offset = [int](16 + $keyLength + $sigLength)
} elseif ($version -eq 3) {
    $headerLength = [System.BitConverter]::ToUInt32($bytes, 8)
    if ($headerLength -eq 0 -or $headerLength -gt 1048576) { throw 'Invalid CRX3 header length.' }
    $offset = [int](12 + $headerLength)
} else {
    throw "Unsupported CRX version: $version"
}

if ($offset -ge $bytes.Length - 4) { throw 'CRX package has no ZIP payload.' }
$zipMagic = [System.Text.Encoding]::ASCII.GetString($bytes, $offset, 2)
if ($zipMagic -ne 'PK') { throw 'CRX payload is not a ZIP archive.' }

$root = Join-Path $env:LOCALAPPDATA 'IE-Reborn'
$extRoot = Join-Path $root 'Extensions'
New-Item -ItemType Directory -Force $extRoot | Out-Null

$zipStream = New-Object System.IO.MemoryStream($bytes, $offset, $bytes.Length - $offset, $false)
$zip = New-Object System.IO.Compression.ZipArchive($zipStream, [System.IO.Compression.ZipArchiveMode]::Read, $false)
try {
    $manifestEntry = $zip.Entries | Where-Object { $_.FullName -eq 'manifest.json' -or $_.FullName -eq 'manifest.json/' } | Select-Object -First 1
    if (-not $manifestEntry) { throw 'CRX package has no manifest.json.' }
    $reader = New-Object System.IO.StreamReader($manifestEntry.Open())
    try { $manifest = $reader.ReadToEnd() | ConvertFrom-Json } finally { $reader.Dispose() }
    if (-not $manifest.name -or -not $manifest.version) { throw 'manifest.json must contain name and version.' }
    if ($manifest.manifest_version -ne 2 -and $manifest.manifest_version -ne 3) {
        throw 'Only Manifest V2/V3 extensions are supported.'
    }

    $safeName = ($manifest.name -replace '[^A-Za-z0-9._-]', '_').Trim('_')
    if (-not $safeName) { $safeName = 'extension' }
    $safeVersion = ($manifest.version -replace '[^A-Za-z0-9._-]', '_')
    $destination = Join-Path $extRoot "${safeName}-${safeVersion}"
    if (Test-Path $destination) {
        if (-not $Force) { throw "Extension already installed: $destination (use -Force to replace)." }
        Remove-Item $destination -Recurse -Force
    }
    New-Item -ItemType Directory -Force $destination | Out-Null

    $destFull = [System.IO.Path]::GetFullPath($destination)
    foreach ($entry in $zip.Entries) {
        if ([string]::IsNullOrEmpty($entry.Name)) { continue }
        $target = [System.IO.Path]::GetFullPath((Join-Path $destination $entry.FullName))
        if (-not $target.StartsWith($destFull + [System.IO.Path]::DirectorySeparatorChar, [System.StringComparison]::OrdinalIgnoreCase)) {
            throw "Unsafe path in CRX package: $($entry.FullName)"
        }
        $parent = Split-Path -Parent $target
        New-Item -ItemType Directory -Force $parent | Out-Null
        $input = $entry.Open()
        $output = [System.IO.File]::Create($target)
        try { $input.CopyTo($output) } finally { $input.Dispose(); $output.Dispose() }
    }
} finally {
    $zip.Dispose()
    $zipStream.Dispose()
}

$extensionsFile = Join-Path $root 'extensions.txt'
$lines = @()
if (Test-Path $extensionsFile) { $lines = @(Get-Content $extensionsFile -Encoding UTF8) }
# A record is "enabled|kind|path"; a file that an older version wrote only
# holds the path of every extension.
$kept = @()
foreach ($line in $lines) {
    if (-not $line -or -not $line.Trim() -or $line.Trim()[0] -eq '#') { $kept += $line; continue }
    $path = $line
    $parts = $line -split '\|', 3
    if ($parts.Count -eq 3) { $path = $parts[2] }
    if ($path.Trim() -eq $destination) { continue }
    $kept += $line
}
$kept += "1|dir|$destination"
[System.IO.File]::WriteAllLines($extensionsFile, $kept, (New-Object System.Text.UTF8Encoding($false)))

Write-Host "Installed $($manifest.name) $($manifest.version) -> $destination"
Write-Host 'Restart IE Reborn so that the extension is loaded.'
