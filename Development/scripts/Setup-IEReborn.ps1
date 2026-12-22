[CmdletBinding()]
param(
    [string]$Repo = 'Playerz-4/ie-reborn',
    [string]$Url = 'https://example.com',
    [switch]$NoLaunch,
    [switch]$SkipDownload
)

$ErrorActionPreference = 'Stop'
$dev = Split-Path -Parent $PSScriptRoot
$root = Split-Path -Parent $dev
$stageRoot = Join-Path $dev 'build\stage'

function Find-Gh {
    $cmd = Get-Command gh.exe -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $fallback = 'C:\Program Files\GitHub CLI\gh.exe'
    if (Test-Path $fallback) { return $fallback }
    throw 'GitHub CLI (gh) not found. Install it or download artifacts manually from GitHub Actions.'
}

function Test-Stage([string]$Arch) {
    $dir = Join-Path $stageRoot $Arch
    foreach ($name in @('IERebornBHO.dll','IERebornBrowser.dll','IERebornBrowser.exe','libcef.dll')) {
        if (-not (Test-Path (Join-Path $dir $name))) { return $false }
    }
    return $true
}

if (-not $SkipDownload) {
    $gh = Find-Gh
    Write-Host "Finding the latest successful Windows Build for $Repo..."
    $run = & $gh run list --repo $Repo --workflow 'Windows Build' --status success --limit 1 --json databaseId,url
    if ($LASTEXITCODE -ne 0 -or -not $run) { throw 'Could not query GitHub Actions runs. Run `gh auth login` or use -SkipDownload.' }
    $runInfo = $run | ConvertFrom-Json | Select-Object -First 1
    if (-not $runInfo.databaseId) { throw 'No successful Windows Build run found.' }
    Write-Host "Downloading artifacts from run $($runInfo.databaseId): $($runInfo.url)"

    $temp = Join-Path $env:TEMP ("ie-reborn-artifacts-" + $runInfo.databaseId)
    if (Test-Path $temp) { Remove-Item $temp -Recurse -Force }
    New-Item -ItemType Directory -Force $temp | Out-Null

    & $gh run download $runInfo.databaseId --repo $Repo --name IEReborn-x64 --name IEReborn-x86 --dir $temp
    if ($LASTEXITCODE -ne 0) { throw 'Artifact download failed.' }

    foreach ($arch in @('x64', 'x86')) {
        $dest = Join-Path $stageRoot $arch
        if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
        New-Item -ItemType Directory -Force $dest | Out-Null
    }
    Copy-Item -Path (Join-Path $temp 'IEReborn-x64\*') -Destination (Join-Path $stageRoot 'x64') -Recurse -Force
    Copy-Item -Path (Join-Path $temp 'IEReborn-x86\*') -Destination (Join-Path $stageRoot 'x86') -Recurse -Force
    Remove-Item $temp -Recurse -Force -ErrorAction SilentlyContinue
}

if (-not (Test-Stage 'x64') -and -not (Test-Stage 'x86')) {
    throw 'No staged build found. Download artifacts or pass -SkipDownload after placing files in Development\build\stage\.'
}

Write-Host 'Creating toolbar icons...'
& (Join-Path $PSScriptRoot 'Create-Icons.ps1')
$iconDir = Join-Path $dev 'build\icons'
$appIcons = Join-Path $env:LOCALAPPDATA 'IE-Reborn\icons'
if (Test-Path $iconDir) {
    New-Item -ItemType Directory -Force $appIcons | Out-Null
    Copy-Item -Path (Join-Path $iconDir '*.ico') -Destination $appIcons -Force
}

Write-Host 'Enabling IE Reborn (per-user HKCU registration)...'
& (Join-Path $PSScriptRoot 'Enable-IEReborn.ps1')

if (-not $NoLaunch) {
    $launcher = Join-Path $root 'Launch-IEReborn.vbs'
    if (Test-Path $launcher) {
        Write-Host "Launching IE Reborn: $Url"
        Start-Process -FilePath 'wscript.exe' -ArgumentList @("`"$launcher`"", "`"$Url`"")
    } else {
        $ie = Join-Path ${env:ProgramFiles} 'Internet Explorer\iexplore.exe'
        if (-not (Test-Path $ie)) { $ie = Join-Path ${env:ProgramFiles(x86)} 'Internet Explorer\iexplore.exe' }
        if (-not (Test-Path $ie)) { throw 'Internet Explorer executable was not found on this system.' }
        Get-Process iexplore -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 500
        Write-Host "Launching Internet Explorer: $Url"
        Start-Process -FilePath $ie -ArgumentList $Url
    }
}

# Create a per-user desktop shortcut so IE Reborn feels like its own app.
try {
    $desktop = [Environment]::GetFolderPath('Desktop')
    if ($desktop -and (Test-Path $desktop)) {
        $shortcutPath = Join-Path $desktop 'IE Reborn.lnk'
        $wsh = New-Object -ComObject WScript.Shell
        $sc = $wsh.CreateShortcut($shortcutPath)
        $sc.TargetPath = Join-Path $env:WINDIR 'System32\wscript.exe'
        $sc.Arguments = '"' + (Join-Path $root 'Launch-IEReborn.vbs') + '"'
        $sc.WorkingDirectory = $root
        $sc.Description = 'IE Reborn - Internet Explorer frame with Chromium (CEF) content'
        $ieIcon = Join-Path ${env:ProgramFiles} 'Internet Explorer\iexplore.exe'
        if (-not (Test-Path $ieIcon)) { $ieIcon = Join-Path ${env:ProgramFiles(x86)} 'Internet Explorer\iexplore.exe' }
        if (Test-Path $ieIcon) { $sc.IconLocation = "$ieIcon,0" }
        $sc.Save()
        Write-Host "Desktop shortcut: $shortcutPath"
    }
} catch {
    Write-Warning "Could not create desktop shortcut: $($_.Exception.Message)"
}

Write-Host ''
Write-Host 'IE Reborn setup finished.'
Write-Host 'Launch it with: Launch-IEReborn.vbs (or the "IE Reborn" desktop shortcut).'
Write-Host 'If you still see normal IE/Trident content, the Chromium overlay BHO did not attach.'
Write-Host 'If Edge opens instead, Windows is forcing the IE-to-Edge redirect on this PC (policy/system-level).'
Write-Host 'Check %LOCALAPPDATA%\IE-Reborn\cef.log and Windows Event Viewer.'
Write-Host 'To undo: powershell -ExecutionPolicy Bypass -File .\Development\scripts\Disable-IEReborn.ps1'