[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$dev = Split-Path -Parent $PSScriptRoot
$iconDir = Join-Path $dev 'build\icons'
New-Item -ItemType Directory -Force $iconDir | Out-Null

Add-Type -AssemblyName System.Drawing

function New-Icon([string]$Name, [System.Drawing.Color]$Color, [char]$Letter) {
    $bitmap = New-Object System.Drawing.Bitmap 32, 32
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.Clear($Color)
    $pen = New-Object System.Drawing.Pen([System.Drawing.Color]::White, 2)
    $graphics.DrawRectangle($pen, 2, 2, 27, 27)
    $font = New-Object System.Drawing.Font('Segoe UI', 16, [System.Drawing.FontStyle]::Bold)
    $brush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::White)
    $graphics.DrawString($Letter.ToString(), $font, $brush, 6, 4)
    $hicon = $bitmap.GetHicon()
    $icon = [System.Drawing.Icon]::FromHandle($hicon)
    $path = Join-Path $iconDir "$Name.ico"
    $stream = [System.IO.File]::Create($path)
    try { $icon.Save($stream) } finally { $stream.Dispose() }
    $icon.Dispose()
    $graphics.Dispose()
    $bitmap.Dispose()
    Write-Host "Created $path"
}

New-Icon 'downloads' ([System.Drawing.Color]::FromArgb(0, 122, 204)) 'D'
New-Icon 'addons'    ([System.Drawing.Color]::FromArgb(43, 135, 74)) 'A'
New-Icon 'profile'   ([System.Drawing.Color]::FromArgb(140, 76, 170)) 'P'
New-Icon 'themes'    ([System.Drawing.Color]::FromArgb(196, 113, 35)) 'T'
