Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'HklmBhoExperiment.ps1')
$script:Passed = 0; $script:Failed = 0
function Assert-True($cond, $msg) { if (-not $cond) { throw "ASSERT FAILED: $msg" } }
function Assert-Equal($a,$b,$msg) { if ("$a" -ne "$b") { throw "ASSERT FAILED: $msg (expected=$b actual=$a)" } }
function Invoke-Test([string]$Name,[scriptblock]$Body) { try { & $Body; $script:Passed++; Write-Host "PASS: $Name" } catch { $script:Failed++; Write-Host "FAIL: $Name"; Write-Host $_ } }
function New-Plan { return Get-Phase753I6Plan -DllPathX64 'C:\temp\x64\Phase75AtlIeIntegration.dll' -DllPathX86 'C:\temp\x86\Phase75AtlIeIntegration.dll' -Clsid '{D7A4B8C1-6D31-4F2A-9E55-100000000001}' }

Invoke-Test '1. no keys existed (dual-arch clean) then rollback restores empty' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $snap = New-Phase753I6Snapshot -Provider $p -Plan $plan
  $apply = Invoke-Phase753I6Apply -Provider $p -Plan $plan
  Assert-True ($apply.CreatedKeys.Count -eq 6) '6 keys created'
  $rb = Invoke-Phase753I6Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  $mm = @(Assert-Phase753I6StateMatchesSnapshot -Provider $p -Snapshot $snap); Assert-Equal $mm.Count 0 'matches snapshot'
}

Invoke-Test '2. all target keys existed with same values' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  foreach($k in $plan.Keys){ $p.NewKey($k) | Out-Null }
  foreach($v in $plan.Values){ $p.SetValueState($v.Key,$v.Name,$v.Kind,$v.Data) }
  $snap = New-Phase753I6Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I6Apply -Provider $p -Plan $plan | Out-Null
  $rb = Invoke-Phase753I6Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  $mm = @(Assert-Phase753I6StateMatchesSnapshot -Provider $p -Snapshot $snap); Assert-Equal $mm.Count 0 'matches snapshot'
}

Invoke-Test '3. pre-existing default and ThreadingModel differ (both arches) restored' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $k64="HKLM:\Software\Classes\CLSID\$($plan.Clsid)"; $i64="$k64\InprocServer32"
  $k86="HKLM:\Software\WOW6432Node\Classes\CLSID\$($plan.Clsid)"; $i86="$k86\InprocServer32"
  $p.NewKey($k64)|Out-Null; $p.SetValueState($k64,'','String','Old64')
  $p.NewKey($i64)|Out-Null; $p.SetValueState($i64,'ThreadingModel','String','Both')
  $p.NewKey($k86)|Out-Null; $p.SetValueState($k86,'','String','Old86')
  $snap = New-Phase753I6Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I6Apply -Provider $p -Plan $plan | Out-Null
  $rb = Invoke-Phase753I6Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  Assert-Equal ($p.GetValueState($k64,'').Data) 'Old64' '64 default restored'
  Assert-Equal ($p.GetValueState($i64,'ThreadingModel').Data) 'Both' '64 threading restored'
  Assert-Equal ($p.GetValueState($k86,'').Data) 'Old86' '86 default restored'
  $mm = @(Assert-Phase753I6StateMatchesSnapshot -Provider $p -Snapshot $snap); Assert-Equal $mm.Count 0 'matches'
}

Invoke-Test '4. unrelated values preserved under pre-existing keys' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $bho64 = "HKLM:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\$($plan.Clsid)"
  $p.NewKey($bho64)|Out-Null; $p.SetValueState($bho64,'Keep','String','keepme'); $p.SetValueState($bho64,'NoExplorer','DWord',[int]0)
  $snap = New-Phase753I6Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I6Apply -Provider $p -Plan $plan | Out-Null
  $rb = Invoke-Phase753I6Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  Assert-Equal ($p.GetValueState($bho64,'Keep').Data) 'keepme' 'unrelated preserved'
  Assert-Equal ($p.GetValueState($bho64,'NoExplorer').Data) 0 'target restored'
  $mm = @(Assert-Phase753I6StateMatchesSnapshot -Provider $p -Snapshot $snap); Assert-Equal $mm.Count 0 'matches'
}

Invoke-Test '5. partial apply failure then rollback restores snapshot' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $snap = New-Phase753I6Snapshot -Provider $p -Plan $plan
  $counter = @{ n=0 }
  $wrapper = [pscustomobject]@{ Inner=$p; Counter=$counter }
  foreach($m in 'TestKey','NewKey','GetValueState','GetChildKeyNames','GetValueNames','RemoveKeyIfEmpty','RemoveValueState','Normalize') { $name=$m; $wrapper | Add-Member -MemberType ScriptMethod -Name $name -Value ([scriptblock]::Create("param([Parameter(ValueFromRemainingArguments=`$true)]`$a) return `$this.Inner.$name.Invoke(`$a)")) }
  $wrapper | Add-Member -MemberType ScriptMethod -Name SetValueState -Value { param([string]$Path,[string]$Name,[string]$Kind,[object]$Data) $this.Counter.n++; if ($this.Counter.n -ge 5) { throw 'simulated mid-apply failure' }; return $this.Inner.SetValueState($Path,$Name,$Kind,$Data) }
  $threw=$false; try { Invoke-Phase753I6Apply -Provider $wrapper -Plan $plan | Out-Null } catch { $threw=$true }
  Assert-True $threw 'apply failed'
  $rb = Invoke-Phase753I6Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb.Ok 'rollback ok'
  $mm = @(Assert-Phase753I6StateMatchesSnapshot -Provider $p -Snapshot $snap); Assert-Equal $mm.Count 0 'matches'
}

Invoke-Test '6. rollback idempotent (twice)' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $snap = New-Phase753I6Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I6Apply -Provider $p -Plan $plan | Out-Null
  $rb1 = Invoke-Phase753I6Rollback -Provider $p -Plan $plan -Snapshot $snap
  $rb2 = Invoke-Phase753I6Rollback -Provider $p -Plan $plan -Snapshot $snap
  Assert-True $rb1.Ok 'first ok'; Assert-True $rb2.Ok 'second ok'
  $mm = @(Assert-Phase753I6StateMatchesSnapshot -Provider $p -Snapshot $snap); Assert-Equal $mm.Count 0 'matches'
}

Invoke-Test '7. rollback error reported (does not falsely succeed)' {
  $p = New-InMemoryRegistryProvider; $plan = New-Plan
  $snap = New-Phase753I6Snapshot -Provider $p -Plan $plan
  Invoke-Phase753I6Apply -Provider $p -Plan $plan | Out-Null
  $wrapper = [pscustomobject]@{ Inner=$p }
  foreach($m in 'TestKey','NewKey','GetValueState','SetValueState','GetChildKeyNames','GetValueNames','RemoveKeyIfEmpty','Normalize') { $name=$m; $wrapper | Add-Member -MemberType ScriptMethod -Name $name -Value ([scriptblock]::Create("param([Parameter(ValueFromRemainingArguments=`$true)]`$a) return `$this.Inner.$name.Invoke(`$a)")) }
  $wrapper | Add-Member -MemberType ScriptMethod -Name RemoveValueState -Value { param([string]$Path,[string]$Name) if ($Name -eq 'NoExplorer') { throw 'simulated remove failure' }; return $this.Inner.RemoveValueState($Path,$Name) }
  $rb = Invoke-Phase753I6Rollback -Provider $wrapper -Plan $plan -Snapshot $snap
  Assert-True (-not $rb.Ok) 'rollback reports failure'
  Assert-True ($rb.Errors.Count -gt 0) 'errors recorded'
}

Invoke-Test '8. scope guard rejects non-target path' {
  $threw=$false
  try { Assert-Phase753I6PlanPathAllowed -Path 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Policies\Ext' -Clsid '{D7A4B8C1-6D31-4F2A-9E55-100000000001}' } catch { $threw=$true }
  Assert-True $threw 'rejected out-of-scope path'
}

Write-Host ""
Write-Host "RESULTS: passed=$($script:Passed) failed=$($script:Failed)"
if ($script:Failed -gt 0) { exit 1 }
