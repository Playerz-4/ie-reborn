param(
  [Parameter(Mandatory=$true)][string]$DumpPath,
  [string]$ExpectedParentClass = 'Chrome_WidgetWin_1',
  [string]$TargetClass = 'Chrome_RenderWidgetHostHWND'
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $DumpPath)) { throw "dump_not_found:$DumpPath" }
$lines = Get-Content -LiteralPath $DumpPath
$rows = @()
foreach ($line in $lines) {
  if ($line -notmatch 'hwnd=0x([0-9A-Fa-f]+)') { continue }
  $hwndHex = $Matches[1]
  $hwnd = [int64]0
  try { $hwnd = [Convert]::ToInt64($hwndHex, 16) } catch { continue }
  $class = ''
  if ($line -match 'class="([^"]+)"') { $class = $Matches[1] }
  $windowPid = 0
  if ($line -match '\bpid=(\d+)') { $windowPid = [int]$Matches[1] }
  $parent = [int64]0
  if ($line -match 'parent=0x([0-9A-Fa-f]+)') { try { $parent = [Convert]::ToInt64($Matches[1], 16) } catch { $parent = 0 } }
  $rows += [pscustomobject]@{ line=$line; hwnd=$hwnd; hwndHex=$hwndHex; class=$class; windowPid=$windowPid; parent=$parent }
}

$cefHosts = @($rows | Where-Object { $_.class -eq $ExpectedParentClass -and $_.hwnd -gt 0 })
if ($cefHosts.Count -eq 0) { throw 'no_cef_host_found' }

$sdv = @($rows | Where-Object { $_.class -eq 'Shell DocObject View' -and $_.hwnd -gt 0 })
$cefHost = $null
foreach ($h in $cefHosts) {
  if ((@($sdv | Select-Object -ExpandProperty hwnd)).Contains($h.parent)) { $cefHost = $h; break }
}
if (-not $cefHost) {
  if ($cefHosts.Count -eq 1) { $cefHost = $cefHosts[0] } else { throw 'ambiguous_cef_host' }
}

$candidates = @($rows | Where-Object { $_.class -eq $TargetClass -and $_.hwnd -gt 0 -and $_.parent -eq $cefHost.hwnd })
if ($candidates.Count -eq 0) {
  $candidates = @($rows | Where-Object { $_.class -eq $TargetClass -and $_.hwnd -gt 0 -and $_.windowPid -eq $cefHost.windowPid -and $cefHost.windowPid -gt 0 })
}
$candidates = @($candidates | Group-Object hwnd | ForEach-Object { $_.Group[0] })
if ($candidates.Count -eq 0) { throw 'no_cef_render_widget_found' }
if ($candidates.Count -gt 1) { throw 'ambiguous_cef_render_widget' }
if ($candidates[0].hwnd -le 0) { throw 'invalid_hwnd' }
if ($candidates[0].class -eq 'Internet Explorer_Server') { throw 'selected_trident_hwnd' }

[pscustomobject]@{
  hwnd = $candidates[0].hwnd
  hwndHex = ('0x{0:X}' -f $candidates[0].hwnd)
  class = $candidates[0].class
  pid = $candidates[0].windowPid
  parent = ('0x{0:X}' -f $candidates[0].parent)
  cefHostHwnd = ('0x{0:X}' -f $cefHost.hwnd)
  cefHostPid = $cefHost.windowPid
} | ConvertTo-Json -Compress
