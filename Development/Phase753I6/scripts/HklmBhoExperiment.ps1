Set-StrictMode -Version Latest

function Get-RegistryViewRoot {
  param([string]$Path)
  if ($Path -match '^(HKCU|HKEY_CURRENT_USER):?\\(.*)$') { return @{ Hive='HKCU'; SubKey=$Matches[2] } }
  if ($Path -match '^(HKLM|HKEY_LOCAL_MACHINE):?\\(.*)$') { return @{ Hive='HKLM'; SubKey=$Matches[2] } }
  throw "Unsupported registry hive in path: $Path"
}
function Open-RegistryKey {
  param([string]$Path,[bool]$Writable)
  $p = Get-RegistryViewRoot -Path $Path
  $base = if ($p.Hive -eq 'HKCU') { [Microsoft.Win32.Registry]::CurrentUser } else { [Microsoft.Win32.Registry]::LocalMachine }
  return $base.OpenSubKey($p.SubKey, $Writable)
}
function New-RealRegistryProvider {
  $obj = [pscustomobject]@{ ProviderName = 'RealRegistry' }
  $obj | Add-Member -MemberType ScriptMethod -Name TestKey -Value { param([string]$Path) return (Test-Path -LiteralPath $Path) }
  $obj | Add-Member -MemberType ScriptMethod -Name NewKey -Value {
    param([string]$Path)
    if (Test-Path -LiteralPath $Path) { return $false }
    New-Item -Path $Path -Force | Out-Null
    return $true
  }
  $obj | Add-Member -MemberType ScriptMethod -Name GetValueState -Value {
    param([string]$Path,[string]$Name)
    if (-not (Test-Path -LiteralPath $Path)) { return [pscustomobject]@{ Exists=$false; Kind=$null; Data=$null } }
    $rk = Open-RegistryKey -Path $Path -Writable:$false
    if ($null -eq $rk) { return [pscustomobject]@{ Exists=$false; Kind=$null; Data=$null } }
    try {
      $valueName = if ($null -eq $Name) { '' } else { $Name }
      $names = @($rk.GetValueNames())
      $has = $false
      foreach($n in $names){ if ([string]$n -eq $valueName) { $has = $true; break } }
      if (-not $has) {
        try { $kindTry = $rk.GetValueKind($valueName) } catch { return [pscustomobject]@{ Exists=$false; Kind=$null; Data=$null } }
        $dataTry = $rk.GetValue($valueName, $null, [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
        return [pscustomobject]@{ Exists=$true; Kind=$kindTry.ToString(); Data=$dataTry }
      }
      $kind = $rk.GetValueKind($valueName).ToString()
      $data = $rk.GetValue($valueName, $null, [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
      return [pscustomobject]@{ Exists=$true; Kind=$kind; Data=$data }
    } finally { $rk.Close() }
  }
  $obj | Add-Member -MemberType ScriptMethod -Name SetValueState -Value {
    param([string]$Path,[string]$Name,[string]$Kind,[object]$Data)
    if (-not (Test-Path -LiteralPath $Path)) { New-Item -Path $Path -Force | Out-Null }
    $rk = Open-RegistryKey -Path $Path -Writable:$true
    if ($null -eq $rk) { throw "Failed to open registry key for write: $Path" }
    try { $valueName = if ($null -eq $Name) { '' } else { $Name }; $rvk = [Microsoft.Win32.RegistryValueKind]::$Kind; $rk.SetValue($valueName, $Data, $rvk) } finally { $rk.Close() }
  }
  $obj | Add-Member -MemberType ScriptMethod -Name RemoveValueState -Value {
    param([string]$Path,[string]$Name)
    if (-not (Test-Path -LiteralPath $Path)) { return $false }
    $rk = Open-RegistryKey -Path $Path -Writable:$true
    if ($null -eq $rk) { return $false }
    try {
      $valueName = if ($null -eq $Name) { '' } else { $Name }
      $names = @($rk.GetValueNames()); $has=$false; foreach($n in $names){ if ([string]$n -eq $valueName) { $has=$true; break } }
      if (-not $has) { try { $null = $rk.GetValueKind($valueName); $has=$true } catch { $has=$false } }
      if (-not $has) { return $false }
      $rk.DeleteValue($valueName, $false); return $true
    } finally { $rk.Close() }
  }
  $obj | Add-Member -MemberType ScriptMethod -Name GetChildKeyNames -Value { param([string]$Path) if (-not (Test-Path -LiteralPath $Path)) { return @() }; $rk = Open-RegistryKey -Path $Path -Writable:$false; if ($null -eq $rk) { return @() }; try { return @($rk.GetSubKeyNames()) } finally { $rk.Close() } }
  $obj | Add-Member -MemberType ScriptMethod -Name GetValueNames -Value { param([string]$Path) if (-not (Test-Path -LiteralPath $Path)) { return @() }; $rk = Open-RegistryKey -Path $Path -Writable:$false; if ($null -eq $rk) { return @() }; try { return @($rk.GetValueNames()) } finally { $rk.Close() } }
  $obj | Add-Member -MemberType ScriptMethod -Name RemoveKeyIfEmpty -Value {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path)) { return $false }
    $rk = Open-RegistryKey -Path $Path -Writable:$false; if ($null -eq $rk) { return $false }
    try { $subs=@($rk.GetSubKeyNames()); $vals=@($rk.GetValueNames()); if ($subs.Count -ne 0 -or $vals.Count -ne 0) { return $false } } finally { $rk.Close() }
    Remove-Item -LiteralPath $Path -Force -ErrorAction Stop; return $true
  }
  return $obj
}

function New-InMemoryRegistryProvider {
  $store = @{}
  $obj = [pscustomobject]@{ ProviderName='InMemory'; Store=$store }
  $obj | Add-Member -MemberType ScriptMethod -Name Normalize -Value { param([string]$Path) return $Path.TrimEnd('\').ToUpperInvariant() }
  $obj | Add-Member -MemberType ScriptMethod -Name TestKey -Value { param([string]$Path) $k=$this.Normalize($Path); return ($this.Store.ContainsKey($k) -and $this.Store[$k].Exists) }
  $obj | Add-Member -MemberType ScriptMethod -Name NewKey -Value {
    param([string]$Path)
    $parts = $Path.TrimEnd('\').Split('\')
    for ($i=1; $i -le $parts.Count; $i++) { $kp = ($parts[0..($i-1)] -join '\'); $nk=$this.Normalize($kp); if (-not $this.Store.ContainsKey($nk)) { $this.Store[$nk] = @{ Exists=$false; Values=@{} } } }
    $k=$this.Normalize($Path); if ($this.Store[$k].Exists) { return $false }; $this.Store[$k].Exists=$true; if ($null -eq $this.Store[$k].Values) { $this.Store[$k].Values=@{} }; return $true
  }
  $obj | Add-Member -MemberType ScriptMethod -Name GetValueState -Value {
    param([string]$Path,[string]$Name)
    $k=$this.Normalize($Path); $name=if($null -eq $Name){''}else{$Name}
    if (-not ($this.Store.ContainsKey($k) -and $this.Store[$k].Exists)) { return [pscustomobject]@{ Exists=$false; Kind=$null; Data=$null } }
    $vals=$this.Store[$k].Values; if (-not $vals.ContainsKey($name)) { return [pscustomobject]@{ Exists=$false; Kind=$null; Data=$null } }
    $v=$vals[$name]; return [pscustomobject]@{ Exists=$true; Kind=$v.Kind; Data=$v.Data }
  }
  $obj | Add-Member -MemberType ScriptMethod -Name SetValueState -Value {
    param([string]$Path,[string]$Name,[string]$Kind,[object]$Data)
    $k=$this.Normalize($Path); if (-not ($this.Store.ContainsKey($k) -and $this.Store[$k].Exists)) { [void]$this.NewKey($Path) }; $name=if($null -eq $Name){''}else{$Name}; $this.Store[$k].Values[$name]=@{Kind=$Kind;Data=$Data}
  }
  $obj | Add-Member -MemberType ScriptMethod -Name RemoveValueState -Value {
    param([string]$Path,[string]$Name)
    $k=$this.Normalize($Path); $name=if($null -eq $Name){''}else{$Name}
    if (-not ($this.Store.ContainsKey($k) -and $this.Store[$k].Exists)) { return $false }
    if (-not $this.Store[$k].Values.ContainsKey($name)) { return $false }
    $this.Store[$k].Values.Remove($name) | Out-Null; return $true
  }
  $obj | Add-Member -MemberType ScriptMethod -Name GetChildKeyNames -Value {
    param([string]$Path)
    $k=$this.Normalize($Path); if (-not ($this.Store.ContainsKey($k) -and $this.Store[$k].Exists)) { return @() }
    $prefix=$k+'\'; $children=@(); foreach($kk in $this.Store.Keys){ if ($this.Store[$kk].Exists -and $kk.StartsWith($prefix)) { $rest=$kk.Substring($prefix.Length); if ($rest.Length -gt 0 -and -not $rest.Contains('\')) { $children += $rest } } }; return @($children | Sort-Object -Unique)
  }
  $obj | Add-Member -MemberType ScriptMethod -Name GetValueNames -Value { param([string]$Path) $k=$this.Normalize($Path); if (-not ($this.Store.ContainsKey($k) -and $this.Store[$k].Exists)) { return @() }; return @($this.Store[$k].Values.Keys) }
  $obj | Add-Member -MemberType ScriptMethod -Name RemoveKeyIfEmpty -Value {
    param([string]$Path)
    $k=$this.Normalize($Path); if (-not ($this.Store.ContainsKey($k) -and $this.Store[$k].Exists)) { return $false }
    $children=@($this.GetChildKeyNames($Path)); $vals=@($this.GetValueNames($Path)); if ($children.Count -eq 0 -and $vals.Count -eq 0) { $this.Store[$k].Exists=$false; $this.Store[$k].Values=@{}; return $true }; return $false
  }
  return $obj
}

function Assert-Phase753I6PlanPathAllowed {
  param([string]$Path,[string]$Clsid)
  $allowed = @(
    "HKLM:\Software\Classes\CLSID\$Clsid",
    "HKLM:\Software\Classes\CLSID\$Clsid\InprocServer32",
    "HKLM:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$Clsid",
    "HKLM:\Software\WOW6432Node\Classes\CLSID\$Clsid",
    "HKLM:\Software\WOW6432Node\Classes\CLSID\$Clsid\InprocServer32",
    "HKLM:\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$Clsid"
  )
  $norm = $Path.TrimEnd('\')
  foreach($a in $allowed){ if ($norm -ieq $a) { return } }
  throw "Refusing out-of-scope registry path: $Path"
}

function Get-Phase753I6Plan {
  param(
    [Parameter(Mandatory=$true)][string]$DllPathX64,
    [Parameter(Mandatory=$true)][string]$DllPathX86,
    [string]$Clsid = '{D7A4B8C1-6D31-4F2A-9E55-100000000001}'
  )
  if ([string]::IsNullOrWhiteSpace($DllPathX64)) { throw 'DllPathX64 required' }
  if ([string]::IsNullOrWhiteSpace($DllPathX86)) { throw 'DllPathX86 required' }
  $keys = @(
    "HKLM:\Software\Classes\CLSID\$Clsid",
    "HKLM:\Software\Classes\CLSID\$Clsid\InprocServer32",
    "HKLM:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$Clsid",
    "HKLM:\Software\WOW6432Node\Classes\CLSID\$Clsid",
    "HKLM:\Software\WOW6432Node\Classes\CLSID\$Clsid\InprocServer32",
    "HKLM:\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$Clsid"
  )
  $values = @(
    @{ Key="HKLM:\Software\Classes\CLSID\$Clsid"; Name=''; Kind='String'; Data='IE Reborn BHO (Phase 7.5 ATL)' },
    @{ Key="HKLM:\Software\Classes\CLSID\$Clsid\InprocServer32"; Name=''; Kind='String'; Data=$DllPathX64 },
    @{ Key="HKLM:\Software\Classes\CLSID\$Clsid\InprocServer32"; Name='ThreadingModel'; Kind='String'; Data='Apartment' },
    @{ Key="HKLM:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$Clsid"; Name='NoExplorer'; Kind='DWord'; Data=[int]1 },

    @{ Key="HKLM:\Software\WOW6432Node\Classes\CLSID\$Clsid"; Name=''; Kind='String'; Data='IE Reborn BHO (Phase 7.5 ATL)' },
    @{ Key="HKLM:\Software\WOW6432Node\Classes\CLSID\$Clsid\InprocServer32"; Name=''; Kind='String'; Data=$DllPathX86 },
    @{ Key="HKLM:\Software\WOW6432Node\Classes\CLSID\$Clsid\InprocServer32"; Name='ThreadingModel'; Kind='String'; Data='Apartment' },
    @{ Key="HKLM:\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$Clsid"; Name='NoExplorer'; Kind='DWord'; Data=[int]1 }
  )
  foreach($k in $keys){ Assert-Phase753I6PlanPathAllowed -Path $k -Clsid $Clsid }
  foreach($v in $values){ Assert-Phase753I6PlanPathAllowed -Path $v.Key -Clsid $Clsid }
  return [ordered]@{ Clsid=$Clsid; DllPathX64=$DllPathX64; DllPathX86=$DllPathX86; Keys=$keys; Values=$values }
}

function Get-RegistryValueSnapshot { param($Provider,[string]$Path,[string]$Name) $s = $Provider.GetValueState($Path,$Name); return [ordered]@{ Name=$Name; Exists=[bool]$s.Exists; Kind=$s.Kind; Data=$s.Data } }
function Get-RegistryKeySnapshot {
  param($Provider,[string]$Path,[string[]]$TargetNames)
  $exists = [bool]$Provider.TestKey($Path)
  $allValues = @(); $targetValues = @()
  if ($exists) { foreach($n in @($Provider.GetValueNames($Path))){ $allValues += (Get-RegistryValueSnapshot -Provider $Provider -Path $Path -Name $n) } }
  foreach($tn in $TargetNames){ $targetValues += (Get-RegistryValueSnapshot -Provider $Provider -Path $Path -Name $tn) }
  $defaultValue = Get-RegistryValueSnapshot -Provider $Provider -Path $Path -Name ''
  return [ordered]@{ Path=$Path; Exists=$exists; DefaultValue=$defaultValue; TargetValues=$targetValues; AllValues=$allValues; ChildKeys=$(if($exists){ @($Provider.GetChildKeyNames($Path)) } else { @() }) }
}
function New-Phase753I6Snapshot {
  param($Provider,[hashtable]$Plan)
  $targetsByKey = @{}
  foreach($v in $Plan.Values){ if (-not $targetsByKey.ContainsKey($v.Key)) { $targetsByKey[$v.Key] = @() }; $targetsByKey[$v.Key] += $v.Name }
  foreach($k in $Plan.Keys){ if (-not $targetsByKey.ContainsKey($k)) { $targetsByKey[$k] = @() } }
  $keys = @(); foreach($k in $Plan.Keys){ $keys += (Get-RegistryKeySnapshot -Provider $Provider -Path $k -TargetNames @($targetsByKey[$k])) }
  return [ordered]@{ CapturedAtUtc=(Get-Date).ToUniversalTime().ToString('o'); Clsid=$Plan.Clsid; DllPathX64=$Plan.DllPathX64; DllPathX86=$Plan.DllPathX86; Keys=$keys }
}
function Save-Phase753I6Snapshot { param([hashtable]$Snapshot,[string]$Path) $dir = Split-Path -Parent $Path; if ($dir -and -not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }; $Snapshot | ConvertTo-Json -Depth 30 | Set-Content -LiteralPath $Path -Encoding UTF8 }
function Read-Phase753I6Snapshot { param([string]$Path) return (Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json -Depth 30) }

function Invoke-Phase753I6Apply {
  param($Provider,[hashtable]$Plan)
  $createdKeys = @(); $createdValues = @(); $changedValues = @()
  foreach($k in ($Plan.Keys | Sort-Object { $_.Length })) { $existed = [bool]$Provider.TestKey($k); if (-not $existed) { $Provider.NewKey($k) | Out-Null; $createdKeys += $k } }
  foreach($v in $Plan.Values) {
    $before = $Provider.GetValueState($v.Key,$v.Name)
    if (-not $before.Exists) { $createdValues += @{ Key=$v.Key; Name=$v.Name } } else { $changedValues += @{ Key=$v.Key; Name=$v.Name; Kind=$before.Kind; Data=$before.Data } }
    $Provider.SetValueState($v.Key,$v.Name,$v.Kind,$v.Data)
  }
  return [ordered]@{ CreatedKeys=$createdKeys; CreatedValues=$createdValues; ChangedValues=$changedValues }
}

function Invoke-Phase753I6Rollback {
  param($Provider,[hashtable]$Plan,$Snapshot)
  $errors = @(); $restored = @(); $removedValues = @(); $removedKeys = @(); $skipped = @()
  foreach($v in $Plan.Values) {
    $keySnap = $null; foreach($ks in $Snapshot.Keys){ if ($ks.Path -eq $v.Key) { $keySnap = $ks; break } }
    if ($null -eq $keySnap) { $errors += "Snapshot missing key: $($v.Key)"; continue }
    $targetSnap = $null; foreach($tv in $keySnap.TargetValues){ if ([string]$tv.Name -eq [string]$v.Name) { $targetSnap = $tv; break } }
    if ($null -eq $targetSnap) { $errors += "Snapshot missing value: $($v.Key)!$($v.Name)"; continue }
    try {
      if ([bool]$targetSnap.Exists) { $Provider.SetValueState($v.Key,$v.Name,[string]$targetSnap.Kind,$targetSnap.Data); $restored += @{ Key=$v.Key; Name=$v.Name; Kind=$targetSnap.Kind; Data=$targetSnap.Data } }
      else { $removed = $Provider.RemoveValueState($v.Key,$v.Name); if ($removed) { $removedValues += @{ Key=$v.Key; Name=$v.Name } } else { $skipped += @{ Key=$v.Key; Name=$v.Name; Reason='value-not-present' } } }
    } catch { $errors += "Rollback value failed: $($v.Key)!$($v.Name): $($_.Exception.Message)" }
  }
  $keysByDepth = @($Plan.Keys | Sort-Object { $_.Length } -Descending)
  foreach($k in $keysByDepth) {
    $keySnap = $null; foreach($ks in $Snapshot.Keys){ if ($ks.Path -eq $k) { $keySnap = $ks; break } }
    if ($null -eq $keySnap) { $errors += "Snapshot missing key record: $k"; continue }
    if ([bool]$keySnap.Exists) { $skipped += @{ Key=$k; Reason='pre-existed' }; continue }
    try {
      if ($Provider.TestKey($k)) {
        $removed = $Provider.RemoveKeyIfEmpty($k)
        if ($removed) { $removedKeys += $k } else { $children=@($Provider.GetChildKeyNames($k)); $vals=@($Provider.GetValueNames($k)); $errors += "Refusing to remove non-empty created key: $k (children=$($children.Count), values=$($vals.Count))" }
      } else { $skipped += @{ Key=$k; Reason='already-missing' } }
    } catch { $errors += "Rollback key failed: ${k}: $($_.Exception.Message)" }
  }
  return [ordered]@{ Ok = ($errors.Count -eq 0); RestoredValues=$restored; RemovedValues=$removedValues; RemovedKeys=$removedKeys; Skipped=$skipped; Errors=$errors }
}

function Assert-Phase753I6StateMatchesSnapshot {
  param($Provider,$Snapshot)
  $mismatches = @()
  foreach($ks in $Snapshot.Keys) {
    $exists = [bool]$Provider.TestKey($ks.Path)
    if ($exists -ne [bool]$ks.Exists) { $mismatches += "Key existence mismatch: $($ks.Path) expected=$($ks.Exists) actual=$exists"; continue }
    if (-not $ks.Exists) { continue }
    foreach($tv in $ks.TargetValues) {
      $actual = $Provider.GetValueState($ks.Path, [string]$tv.Name)
      if ([bool]$actual.Exists -ne [bool]$tv.Exists) { $mismatches += "Value existence mismatch: $($ks.Path)!$($tv.Name) expected=$($tv.Exists) actual=$($actual.Exists)"; continue }
      if (-not $tv.Exists) { continue }
      if ([string]$actual.Kind -ne [string]$tv.Kind) { $mismatches += "Value kind mismatch: $($ks.Path)!$($tv.Name) expected=$($tv.Kind) actual=$($actual.Kind)" }
      if ("$($actual.Data)" -ne "$($tv.Data)") { $mismatches += "Value data mismatch: $($ks.Path)!$($tv.Name) expected=$($tv.Data) actual=$($actual.Data)" }
    }
    foreach($av in $ks.AllValues) {
      $actual = $Provider.GetValueState($ks.Path, [string]$av.Name)
      if (-not $actual.Exists) { $mismatches += "Preexisting value missing: $($ks.Path)!$($av.Name)"; continue }
      if ([string]$actual.Kind -ne [string]$av.Kind) { $mismatches += "Preexisting value kind mismatch: $($ks.Path)!$($av.Name) expected=$($av.Kind) actual=$($actual.Kind)" }
      if ("$($actual.Data)" -ne "$($av.Data)") { $mismatches += "Preexisting value data mismatch: $($ks.Path)!$($av.Name) expected=$($av.Data) actual=$($actual.Data)" }
    }
  }
  return @($mismatches)
}
