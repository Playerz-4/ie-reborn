<# 
ReB0rn IE Integration Registration (Phase 7.5.3I)
SAFE BY DEFAULT: no registry writes unless -ApplyRegistryWrites is set AND explicit disposable-runner authorization string is YES.
Never use on school/personal machine. Disposable GitHub-hosted windows-2022 runner only for writes.
#>
[CmdletBinding()]
param(
  [ValidateSet('Manifest','Verify','Install','Repair','Uninstall','Rollback')][string]$Action = 'Manifest',
  [ValidateSet('x64','x86')][string]$Arch = 'x64',
  [string]$BhoDllPath,
  [string]$DocObjectDllPath,
  [switch]$ClearRebornAddonFlags,
  [switch]$ApplyRegistryWrites,
  [string]$DisposableRunnerAuthorization = 'NO',
  [string]$FlagsBackupPath
)

$ErrorActionPreference = 'Stop'
$BHO_CLSID = '{D7A4B8C1-6D31-4F2A-9E55-100000000001}'
$DOC_CLSID = '{D7A4B8C1-6D31-4F2A-9E55-100000000002}' # ReB0rn DocObject (separate; verified no repo collision)
$CAT_BHO = '{31CAF6E4-D6AA-4090-A050-A5AC8972E9EF}' # investigated category (see report)

function Assert-WriteAuthorized {
  if (-not $ApplyRegistryWrites) { throw 'SAFE STOP: registry write requested by action but -ApplyRegistryWrites not set.' }
  if ($DisposableRunnerAuthorization -ne 'YES_DISPOSABLE_RUNNER') {
    throw 'SAFE STOP: explicit disposable-runner authorization required (-DisposableRunnerAuthorization YES_DISPOSABLE_RUNNER). Never run writes on school laptop.'
  }
}

function Get-ViewRoot([string]$arch) {
  if ($arch -eq 'x64') { return 'HKLM:\SOFTWARE\Classes' } # native 64-bit view on 64-bit process
  return 'HKLM:\SOFTWARE\WOW6432Node\Classes' # 32-bit view
}

function Get-BhoDiscoveryPath([string]$arch) {
  if ($arch -eq 'x64') { return "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$BHO_CLSID" }
  return "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$BHO_CLSID"
}

function Get-PreApprovedPath([string]$arch, [string]$clsid) {
  if ($arch -eq 'x64') { return "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Ext\PreApproved\$clsid" }
  return "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Ext\PreApproved\$clsid"
}

function Get-FlagsPath([string]$clsid) {
  # HKCU is per-user; only touched when explicitly requested and authorized.
  return "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Ext\Settings\$clsid"
}

function Get-Manifest {
  $classes = Get-ViewRoot $Arch
  [pscustomobject]@{
    Arch = $Arch
    BhoClsid = $BHO_CLSID
    DocObjectClsid = $DOC_CLSID
    BhoComKey = "$classes\CLSID\$BHO_CLSID"
    BhoInproc = "$classes\CLSID\$BHO_CLSID\InprocServer32"
    BhoDll = $BhoDllPath
    DocComKey = "$classes\CLSID\$DOC_CLSID"
    DocInproc = "$classes\CLSID\$DOC_CLSID\InprocServer32"
    DocDll = $DocObjectDllPath
    BhoDiscovery = Get-BhoDiscoveryPath $Arch
    BhoNoExplorer = @{ Name='NoExplorer'; Type='DWord'; Value=1; Meaning='Investigated: IE/Explorer BHO context marker; applied only when justified/tested.' }
    ImplementedCategory = "$classes\CLSID\$BHO_CLSID\Implemented Categories\$CAT_BHO"
    PreApprovedBho = Get-PreApprovedPath $Arch $BHO_CLSID
    PreApprovedDoc = Get-PreApprovedPath $Arch $DOC_CLSID
    HkcuFlagsBho = Get-FlagsPath $BHO_CLSID
    HkcuFlagsDoc = Get-FlagsPath $DOC_CLSID
    ClearFlagsExplicitOptIn = [bool]$ClearRebornAddonFlags
    Notes = @(
      'No registry writes in Manifest/Verify modes.',
      'PreApproved key creation is a registration capability only; actual effect on WS2022 must be runtime-verified.',
      'Flags are never blindly modified; only ReB0rn CLSIDs; backup+restore required.'
    )
  }
}

function Write-Manifest {
  $m = Get-Manifest
  $m | ConvertTo-Json -Depth 6
}

function Test-Dll([string]$path) {
  if (-not $path) { return @{ Present=$false; Path=$path } }
  if (-not (Test-Path $path)) { return @{ Present=$false; Path=$path } }
  $bytes=[System.IO.File]::ReadAllBytes($path)
  $peoff=[BitConverter]::ToInt32($bytes,0x3C); $machine=[BitConverter]::ToUInt16($bytes,$peoff+4)
  $hash=(Get-FileHash $path -Algorithm SHA256).Hash
  @{ Present=$true; Path=(Resolve-Path $path).Path; SHA256=$hash; Machine=('0x{0:X4}' -f $machine) }
}

function Backup-Flags([string]$clsid) {
  $path = Get-FlagsPath $clsid
  $obj = [ordered]@{ Clsid=$clsid; Path=$path; Exists=(Test-Path $path); FlagsExists=$false; FlagsType=$null; FlagsValue=$null }
  if (Test-Path $path) {
    $p = Get-ItemProperty -Path $path -ErrorAction SilentlyContinue
    if ($null -ne $p -and ($p.PSObject.Properties.Name -contains 'Flags')) {
      $obj.FlagsExists = $true
      $obj.FlagsValue = $p.Flags
      try { $obj.FlagsType = (Get-Item -Path $path).GetValueKind('Flags').ToString() } catch { $obj.FlagsType = 'Unknown' }
    }
  }
  return [pscustomobject]$obj
}

function Do-Verify {
  $m = Get-Manifest
  $checks = [ordered]@{}
  foreach ($k in 'BhoComKey','BhoInproc','DocComKey','DocInproc','BhoDiscovery','ImplementedCategory','PreApprovedBho','PreApprovedDoc','HkcuFlagsBho','HkcuFlagsDoc') {
    $checks[$k] = @{ Path=$m.$k; Exists=(Test-Path $m.$k) }
  }
  [pscustomobject]@{ Action='Verify'; Arch=$Arch; Manifest=$m; Checks=$checks; BhoDll=(Test-Dll $BhoDllPath); DocDll=(Test-Dll $DocObjectDllPath); FlagsBho=(Backup-Flags $BHO_CLSID); FlagsDoc=(Backup-Flags $DOC_CLSID) } | ConvertTo-Json -Depth 8
}

function Set-ClsRegistration([string]$clsid,[string]$name,[string]$dll,[string]$classesRoot) {
  $clsRoot = Join-Path $classesRoot "CLSID\$clsid"
  New-Item -Path $clsRoot -Force | Out-Null
  Set-Item -Path $clsRoot -Value $name
  New-Item -Path (Join-Path $clsRoot 'InprocServer32') -Force | Out-Null
  Set-Item -Path (Join-Path $clsRoot 'InprocServer32') -Value $dll
  New-ItemProperty -Path (Join-Path $clsRoot 'InprocServer32') -Name ThreadingModel -Value 'Apartment' -PropertyType String -Force | Out-Null
}

function Do-Install {
  Assert-WriteAuthorized
  if (-not $BhoDllPath -or -not (Test-Path $BhoDllPath)) { throw 'Verified BhoDllPath required' }
  if (-not $DocObjectDllPath -or -not (Test-Path $DocObjectDllPath)) { throw 'Verified DocObjectDllPath required' }
  $m = Get-Manifest
  $classes = Get-ViewRoot $Arch
  # Backup flags before any HKCU change
  $flagsBackup = @{ Bho=(Backup-Flags $BHO_CLSID); Doc=(Backup-Flags $DOC_CLSID); Timestamp=(Get-Date).ToString('o') }
  if ($FlagsBackupPath) { $flagsBackup | ConvertTo-Json -Depth 8 | Set-Content -Path $FlagsBackupPath -Encoding UTF8 }

  Set-ClsRegistration $BHO_CLSID 'IE Reborn BHO' (Resolve-Path $BhoDllPath).Path $classes
  Set-ClsRegistration $DOC_CLSID 'IE Reborn DocObject' (Resolve-Path $DocObjectDllPath).Path $classes

  # BHO discovery (HKLM)
  New-Item -Path $m.BhoDiscovery -Force | Out-Null
  Set-Item -Path $m.BhoDiscovery -Value 'IE Reborn BHO'
  New-ItemProperty -Path $m.BhoDiscovery -Name NoExplorer -Value 1 -PropertyType DWord -Force | Out-Null

  # Implemented category (investigated)
  New-Item -Path $m.ImplementedCategory -Force | Out-Null

  # PreApproved (registration capability; effect not assumed)
  New-Item -Path $m.PreApprovedBho -Force | Out-Null
  New-Item -Path $m.PreApprovedDoc -Force | Out-Null

  # Flags: explicit opt-in only, own CLSIDs only, preserve unrelated values
  $flagsResult = @()
  foreach ($clsid in @($BHO_CLSID,$DOC_CLSID)) {
    $before = Backup-Flags $clsid
    $entry = [ordered]@{ Clsid=$clsid; Before=$before; Action='preserved' }
    if ($ClearRebornAddonFlags) {
      $p = Get-FlagsPath $clsid
      if (Test-Path $p) {
        $props = (Get-ItemProperty -Path $p -ErrorAction SilentlyContinue).PSObject.Properties.Name
        if ($props -contains 'Flags') {
          Remove-ItemProperty -Path $p -Name 'Flags' -ErrorAction Stop
          $entry.Action = 'cleared-explicit-opt-in'
        } else { $entry.Action = 'no-flags-value' }
      } else { $entry.Action = 'no-settings-key' }
    }
    $entry.After = Backup-Flags $clsid
    $flagsResult += [pscustomobject]$entry
  }

  [pscustomobject]@{ Action='Install'; Arch=$Arch; Manifest=$m; Flags=$flagsResult; FlagsBackup=$flagsBackup } | ConvertTo-Json -Depth 8
}

function Do-Uninstall {
  Assert-WriteAuthorized
  $m = Get-Manifest
  # Restore flags if backup provided
  $restore = @()
  if ($FlagsBackupPath -and (Test-Path $FlagsBackupPath)) {
    $backup = Get-Content $FlagsBackupPath -Raw | ConvertFrom-Json
    foreach ($item in @($backup.Bho,$backup.Doc)) {
      $path = $item.Path
      if ($item.FlagsExists) {
        New-Item -Path $path -Force | Out-Null
        New-ItemProperty -Path $path -Name Flags -Value ([int]$item.FlagsValue) -PropertyType DWord -Force | Out-Null
        $restore += "restored:$($item.Clsid)"
      } else {
        # if no flags existed before, do not invent one; remove only if we created nothing else
        $restore += "no-restore-needed:$($item.Clsid)"
      }
    }
  }
  foreach ($path in @($m.ImplementedCategory,$m.BhoInproc,$m.BhoComKey,$m.DocInproc,$m.DocComKey,$m.BhoDiscovery,$m.PreApprovedBho,$m.PreApprovedDoc)) {
    if (Test-Path $path) { Remove-Item -Path $path -Recurse -Force -ErrorAction SilentlyContinue }
  }
  [pscustomobject]@{ Action='Uninstall'; Arch=$Arch; Removed=$m; FlagsRestore=$restore } | ConvertTo-Json -Depth 8
}

switch ($Action) {
  'Manifest' { Write-Manifest }
  'Verify'   { Do-Verify }
  'Install'  { Do-Install }
  'Repair'   { Do-Install }
  'Rollback' { Do-Uninstall }
  'Uninstall'{ Do-Uninstall }
}
