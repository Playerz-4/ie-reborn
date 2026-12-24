Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'HkcuBhoExperiment.ps1')

$script:Passed = 0
$script:Failed = 0
function Assert-True($cond, $msg) { if (-not $cond) { throw "ASSERT FAILED: $msg" } }
function Assert-Equal($a,$b,$msg) { if ("$a" -ne "$b") { throw "ASSERT FAILED: $msg (expected=$b actual=$a)" } }
function Invoke-Test([string]$Name,[scriptblock]$Body) {
  try { & $Body; $script:Passed++; Write-Host "PASS: $Name" }
  catch { $script:Failed++; Write-Host "FAIL: $Name"; Write-Host $_ }
}

function New-Plan { return Get-Phase753I1Plan -DllPath 'C:\temp\Phase75AtlIeIntegration.dll' -Clsid '{D7A4B8C1-6D31-4F2A-9E55-100000000001}' }

Invoke-Test '1. no keys existed before registration' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  $apply = Invoke-Phase753I1Apply -Provider $p -Plan $plan
  Assert-True ($apply.CreatedKeys.Count -gt 0) 'keys created'
  $rb = Invoke-Phase753I1Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  $mm = @(Assert-Phase753I1StateMatchesSnapshot -Provider $p -Snapshot $snap)
  Assert-Equal $mm.Count 0 'state matches snapshot'
}

Invoke-Test '2. all target keys already existed' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  foreach($k in $plan.Keys){ $p.NewKey($k) | Out-Null }
  foreach($v in $plan.Values){ $p.SetValueState($v.Key,$v.Name,$v.Kind,$v.Data) }
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  $apply = Invoke-Phase753I1Apply -Provider $p -Plan $plan
  Assert-Equal $apply.CreatedKeys.Count 0 'no keys created'
  $rb = Invoke-Phase753I1Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  $mm = @(Assert-Phase753I1StateMatchesSnapshot -Provider $p -Snapshot $snap)
  Assert-Equal $mm.Count 0 'state matches snapshot'
}

Invoke-Test '3. only CLSID key existed' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $p.NewKey("HKCU:\Software\Classes\CLSID\$($plan.Clsid)") | Out-Null
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I1Apply -Provider $p -Plan $plan | Out-Null
  $rb = Invoke-Phase753I1Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  Assert-True $p.TestKey("HKCU:\Software\Classes\CLSID\$($plan.Clsid)") 'preexisting clsid key preserved'
  $mm = @(Assert-Phase753I1StateMatchesSnapshot -Provider $p -Snapshot $snap)
  Assert-Equal $mm.Count 0 'state matches snapshot'
}

Invoke-Test '4. only BHO discovery key existed' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $p.NewKey("HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$($plan.Clsid)") | Out-Null
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I1Apply -Provider $p -Plan $plan | Out-Null
  $rb = Invoke-Phase753I1Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  $mm = @(Assert-Phase753I1StateMatchesSnapshot -Provider $p -Snapshot $snap)
  Assert-Equal $mm.Count 0 'state matches snapshot'
}

Invoke-Test '5. default CLSID value already had different data' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $clsidKey = "HKCU:\Software\Classes\CLSID\$($plan.Clsid)"
  $p.NewKey($clsidKey) | Out-Null
  $p.SetValueState($clsidKey,'','String','Original CLSID Name')
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I1Apply -Provider $p -Plan $plan | Out-Null
  $rb = Invoke-Phase753I1Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  $val = $p.GetValueState($clsidKey,'')
  Assert-Equal $val.Data 'Original CLSID Name' 'default restored'
  $mm = @(Assert-Phase753I1StateMatchesSnapshot -Provider $p -Snapshot $snap)
  Assert-Equal $mm.Count 0 'state matches snapshot'
}

Invoke-Test '6. ThreadingModel already existed with different data' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $clsidKey = "HKCU:\Software\Classes\CLSID\$($plan.Clsid)"
  $inproc = "HKCU:\Software\Classes\CLSID\$($plan.Clsid)\InprocServer32"
  $p.NewKey($clsidKey) | Out-Null
  $p.NewKey($inproc) | Out-Null
  $p.SetValueState($inproc,'ThreadingModel','String','Both')
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I1Apply -Provider $p -Plan $plan | Out-Null
  $rb = Invoke-Phase753I1Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  $val = $p.GetValueState($inproc,'ThreadingModel')
  Assert-Equal $val.Data 'Both' 'threading model restored'
  $mm = @(Assert-Phase753I1StateMatchesSnapshot -Provider $p -Snapshot $snap)
  Assert-Equal $mm.Count 0 'state matches snapshot'
}

Invoke-Test '7. NoExplorer already existed with different data' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $bho = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$($plan.Clsid)"
  $p.NewKey($bho) | Out-Null
  $p.SetValueState($bho,'NoExplorer','DWord',[int]0)
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I1Apply -Provider $p -Plan $plan | Out-Null
  $rb = Invoke-Phase753I1Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  $val = $p.GetValueState($bho,'NoExplorer')
  Assert-Equal $val.Data 0 'NoExplorer restored'
  Assert-Equal $val.Kind 'DWord' 'NoExplorer kind restored'
}

Invoke-Test '8. unrelated registry values existed' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $clsidKey = "HKCU:\Software\Classes\CLSID\$($plan.Clsid)"
  $bho = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$($plan.Clsid)"
  $p.NewKey($clsidKey) | Out-Null
  $p.SetValueState($clsidKey,'KeepMe','String','keep')
  $p.NewKey($bho) | Out-Null
  $p.SetValueState($bho,'Other','DWord',[int]42)
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I1Apply -Provider $p -Plan $plan | Out-Null
  $rb = Invoke-Phase753I1Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  $keep = $p.GetValueState($clsidKey,'KeepMe')
  Assert-Equal $keep.Data 'keep' 'unrelated value preserved'
  $other = $p.GetValueState($bho,'Other')
  Assert-Equal $other.Data 42 'unrelated bho value preserved'
  $mm = @(Assert-Phase753I1StateMatchesSnapshot -Provider $p -Snapshot $snap)
  Assert-Equal $mm.Count 0 'state matches snapshot'
}

Invoke-Test '9. registration failed halfway through' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  # wrap provider to fail on 3rd SetValueState
  $real = $p
  $counter = @{ n = 0 }
  $wrapper = [pscustomobject]@{ Inner=$real; Counter=$counter }
  foreach($m in 'TestKey','NewKey','GetValueState','GetChildKeyNames','GetValueNames','RemoveKeyIfEmpty','RemoveKeyTree','RemoveValueState','Normalize') {
    $name=$m; $wrapper | Add-Member -MemberType ScriptMethod -Name $name -Value ([scriptblock]::Create("param([Parameter(ValueFromRemainingArguments=`$true)]`$a) return `$this.Inner.$name.Invoke(`$a)"))
  }
  $wrapper | Add-Member -MemberType ScriptMethod -Name SetValueState -Value {
    param([string]$Path,[string]$Name,[string]$Kind,[object]$Data)
    $this.Counter.n++
    if ($this.Counter.n -ge 3) { throw 'simulated mid-registration failure' }
    return $this.Inner.SetValueState($Path,$Name,$Kind,$Data)
  }
  $threw = $false
  try { Invoke-Phase753I1Apply -Provider $wrapper -Plan $plan | Out-Null } catch { $threw = $true }
  Assert-True $threw 'apply failed halfway'
  $rb = Invoke-Phase753I1Rollback -Provider $real -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok after partial apply'
  $mm = @(Assert-Phase753I1StateMatchesSnapshot -Provider $real -Snapshot $snap)
  Assert-Equal $mm.Count 0 'state matches snapshot after partial failure'
}

Invoke-Test '10. rollback executed twice' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I1Apply -Provider $p -Plan $plan | Out-Null
  $rb1 = Invoke-Phase753I1Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb1.Ok 'first rollback ok'
  $rb2 = Invoke-Phase753I1Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb2.Ok 'second rollback ok/idempotent'
  $mm = @(Assert-Phase753I1StateMatchesSnapshot -Provider $p -Snapshot $snap)
  Assert-Equal $mm.Count 0 'state matches snapshot'
}

Invoke-Test '11. rollback encountered an error' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $snap = New-Phase753I1Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I1Apply -Provider $p -Plan $plan | Out-Null
  # wrapper that fails on RemoveValueState for NoExplorer
  $wrapper = [pscustomobject]@{ Inner=$p }
  foreach($m in 'TestKey','NewKey','GetValueState','SetValueState','GetChildKeyNames','GetValueNames','RemoveKeyIfEmpty','RemoveKeyTree','Normalize') {
    $name=$m; $wrapper | Add-Member -MemberType ScriptMethod -Name $name -Value ([scriptblock]::Create("param([Parameter(ValueFromRemainingArguments=`$true)]`$a) return `$this.Inner.$name.Invoke(`$a)"))
  }
  $wrapper | Add-Member -MemberType ScriptMethod -Name RemoveValueState -Value {
    param([string]$Path,[string]$Name)
    if ($Name -eq 'NoExplorer') { throw 'simulated rollback delete error' }
    return $this.Inner.RemoveValueState($Path,$Name)
  }
  $rb = Invoke-Phase753I1Rollback -Provider $wrapper -Plan $plan -Snapshot $snap
  Assert-True (-not $rb.Ok) 'rollback reports failure'
  Assert-True ($rb.Errors.Count -gt 0) 'error recorded'
}

Write-Host ""
Write-Host "RESULTS: passed=$($script:Passed) failed=$($script:Failed)"
if ($script:Failed -gt 0) { exit 1 }

