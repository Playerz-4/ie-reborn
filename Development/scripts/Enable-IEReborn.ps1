[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$dev = Split-Path -Parent $PSScriptRoot
$stageRoot = Join-Path $dev 'build\stage'
$iconDir = Join-Path $dev 'build\icons'

$bho = '{49255D8D-9D2A-4BFB-868F-4A26EA97D73E}'
$buttons = @(
    @{ Guid = '{10116B00-E95D-4AB0-9FBA-F5F0F4847702}'; Text = 'Downloads'; Icon = 'downloads.ico' },
    @{ Guid = '{4220F79E-8F82-4C48-A555-EFFB78079C01}'; Text = 'Add-ons';   Icon = 'addons.ico' },
    @{ Guid = '{5A9B86D6-B518-4CB2-8F11-66F807AE8F59}'; Text = 'Profile';   Icon = 'profile.ico' },
    @{ Guid = '{69A3856E-6E22-4E2C-BB5F-5BA44E07DDA3}'; Text = 'Themes';    Icon = 'themes.ico' }
)
$shellExecClsid = '{1FBA04EE-3024-11D2-8F1F-0000F87ABD16}'

$classes = @($bho) + @($buttons | ForEach-Object { $_.Guid })
$touched = @()
foreach ($g in $classes) {
    $touched += "HKCU\Software\Classes\CLSID\$g"
    $touched += "HKCU\Software\Classes\Wow6432Node\CLSID\$g"
}
$touched += "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$bho"
$touched += "HKCU\Software\Wow6432Node\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$bho"
foreach ($b in $buttons) {
    $touched += "HKCU\Software\Microsoft\Internet Explorer\Extensions\$($b.Guid)"
    $touched += "HKCU\Software\Wow6432Node\Microsoft\Internet Explorer\Extensions\$($b.Guid)"
}

$backup = Join-Path $dev "backups\$(Get-Date -Format yyyyMMdd-HHmmss)"
New-Item -ItemType Directory -Force $backup | Out-Null
foreach ($key in $touched) {
    $file = Join-Path $backup (($key -replace '[\\/:]', '_') + '.reg')
    $prev = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    & reg.exe export $key $file /y 2>$null | Out-Null
    $ErrorActionPreference = $prev
}
Write-Host "Registry backup: $backup"

function Set-Clsid([string]$HivePath, [string]$Guid, [string]$Dll) {
    $key = "$HivePath\$Guid\InprocServer32"
    New-Item -Path $key -Force | Out-Null
    Set-ItemProperty -Path $key -Name '(default)' -Value $Dll
    Set-ItemProperty -Path $key -Name 'ThreadingModel' -Value 'Apartment'
}

foreach ($arch in @(@{ Name = 'x64'; Hive = 'HKCU:\Software\Classes\CLSID'; DllName = 'IERebornBHO.dll' },
                     @{ Name = 'x86'; Hive = 'HKCU:\Software\Classes\Wow6432Node\CLSID'; DllName = 'IERebornBHO.dll' })) {
    $stage = Join-Path $stageRoot $arch.Name
    $dll = Join-Path $stage $arch.DllName
    if (-not (Test-Path $dll)) {
        Write-Warning "Skipping $($arch.Name): $dll not found. Run Build.ps1 first."
        continue
    }
    foreach ($g in $classes) { Set-Clsid $arch.Hive $g $dll }
    Write-Host "Registered $($arch.Name) COM objects."
}

$bhoKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\' + $bho
$bhoKey32 = 'HKCU:\Software\Wow6432Node\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\' + $bho
foreach ($key in @($bhoKey, $bhoKey32)) {
    New-Item -Path $key -Force | Out-Null
    Set-ItemProperty -Path $key -Name '(default)' -Value 'IE Reborn Chromium Bridge'
}

foreach ($b in $buttons) {
    $icon = Join-Path $iconDir $b.Icon
    if (-not (Test-Path $icon)) { throw "Missing icon: $icon. Run Create-Icons.ps1 first." }
    foreach ($base in @('HKCU:\Software\Microsoft\Internet Explorer\Extensions',
                        'HKCU:\Software\Wow6432Node\Microsoft\Internet Explorer\Extensions')) {
        $key = "$base\$($b.Guid)"
        New-Item -Path $key -Force | Out-Null
        Set-ItemProperty -Path $key -Name '(default)' -Value "IE Reborn $($b.Text)"
        Set-ItemProperty -Path $key -Name 'ButtonText' -Value $b.Text
        Set-ItemProperty -Path $key -Name 'MenuText' -Value "IE Reborn: $($b.Text)"
        Set-ItemProperty -Path $key -Name 'CLSID' -Value $shellExecClsid
        Set-ItemProperty -Path $key -Name 'ClsidExtension' -Value $b.Guid
        Set-ItemProperty -Path $key -Name 'Icon' -Value $icon
        Set-ItemProperty -Path $key -Name 'HotIcon' -Value $icon
        Set-ItemProperty -Path $key -Name 'Default Visible' -Value 'Yes'
    }
}

Write-Host 'Enabled IE Reborn for the current user. Restart Internet Explorer completely before testing.'
Write-Host "To disable: powershell -ExecutionPolicy Bypass -File .\Disable-IEReborn.ps1"
