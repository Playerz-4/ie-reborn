[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$url = 'https://aka.ms/vs/17/release/vs_BuildTools.exe'
$installer = Join-Path $env:TEMP 'vs_BuildTools.exe'

Write-Host 'Downloading Visual Studio 2022 Build Tools bootstrapper...'
Invoke-WebRequest -Uri $url -OutFile $installer -UseBasicParsing

$arguments = @(
    '--wait',
    '--passive',
    '--norestart',
    '--add', 'Microsoft.VisualStudio.Workload.VCTools',
    '--add', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
    '--add', 'Microsoft.VisualStudio.Component.VC.ATL',
    '--add', 'Microsoft.VisualStudio.Component.VC.ATLMFC',
    '--add', 'Microsoft.VisualStudio.Component.Windows11SDK.22621',
    '--add', 'Microsoft.VisualStudio.Component.VC.CMake.Project'
)

Write-Host 'Launching installer. Approve the UAC prompt if Windows asks.'
$process = Start-Process -FilePath $installer -ArgumentList $arguments -Wait -PassThru
if ($process.ExitCode -ne 0) {
    throw "Visual Studio installer exited with code $($process.ExitCode). 1602 means the install was canceled; rerun as Administrator."
}

Write-Host 'Visual Studio Build Tools installed. Restart this shell before building.'
