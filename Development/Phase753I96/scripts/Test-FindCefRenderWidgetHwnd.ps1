param([string]$ArtifactRoot = (Join-Path (Get-Location) 'artifacts/phase753i96-hwnd-parser'))
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $ArtifactRoot | Out-Null
$summary = Join-Path $ArtifactRoot 'hwnd_parser_tests.txt'
$results = [ordered]@{}
function Write-Result([string]$name,[bool]$ok,[string]$detail) {
  $results[$name] = @{ ok = $ok; detail = $detail }
  $line = "{0}={1} {2}" -f $name, ($(if($ok){'PASS'}else{'FAIL'})), $detail
  $line | Tee-Object -FilePath $summary -Append | Out-Host
}
function Expect-Reject([string]$name,[scriptblock]$block) {
  try { & $block | Out-Null; Write-Result $name $false 'unexpected success' }
  catch {
    $m = $_.Exception.Message
    $ok = $m -match 'no_cef_host_found|no_cef_render_widget_found|ambiguous_cef_host|ambiguous_cef_render_widget|invalid_hwnd|dump_not_found|selected_trident_hwnd'
    Write-Result $name $ok $m
  }
}
$finder = 'Development/Phase753I96/scripts/Find-CefRenderWidgetHwnd.ps1'
$fixture = 'Development/Phase753I96/tests/fixtures/windows-53161234962-before-resize.txt'

try {
  $j = & $finder -DumpPath $fixture | ConvertFrom-Json
  $ok = ($j.class -eq 'Chrome_RenderWidgetHostHWND' -and [int64]$j.hwnd -eq 0x20302 -and [int64]$j.cefHostPid -gt 0 -and $j.cefHostHwnd -eq '0x400C2')
  Write-Result 'actual_dump' $ok ("hwnd=$($j.hwndHex) class=$($j.class) host=$($j.cefHostHwnd)")
} catch { Write-Result 'actual_dump' $false $_.Exception.Message }

$tmp = Join-Path $ArtifactRoot 'reordered.txt'
@(
  'TOP hwnd=0x10216 pid=2420 class="IEFrame" visible=1'
  '  CHILD class="Shell DocObject View" pid=1868 hwnd=0x202A0 parent=0x10298 visible=1'
  '  CHILD class="Chrome_WidgetWin_1" pid=5812 hwnd=0x400C2 parent=0x202A0 visible=1'
  '  CHILD class="Chrome_RenderWidgetHostHWND" pid=5812 hwnd=0x20302 parent=0x400C2 visible=1'
  '  CHILD class="Internet Explorer_Server" pid=1868 hwnd=0x202A2 parent=0x202A0 visible=1'
) | Set-Content $tmp -Encoding UTF8
try { $j = & $finder -DumpPath $tmp | ConvertFrom-Json; Write-Result 'reordered_fields' ($j.hwndHex -eq '0x20302') "hwnd=$($j.hwndHex)" } catch { Write-Result 'reordered_fields' $false $_.Exception.Message }

$tmp2 = Join-Path $ArtifactRoot 'hexcase.txt'
@(
  '  CHILD hwnd=0x202a0 pid=1868 class="Shell DocObject View" visible=1 parent=0x10298'
  '  CHILD hwnd=0x400c2 pid=5812 class="Chrome_WidgetWin_1" visible=1 parent=0x202a0'
  '  CHILD hwnd=0x2030b pid=5812 class="Chrome_RenderWidgetHostHWND" visible=1 parent=0x400c2'
  '  CHILD hwnd=0x202a2 pid=1868 class="Internet Explorer_Server" visible=1 parent=0x202a0'
) | Set-Content $tmp2 -Encoding UTF8
try { $j = & $finder -DumpPath $tmp2 | ConvertFrom-Json; Write-Result 'hex_case' ([int64]$j.hwnd -eq 0x2030b) "hwnd=$($j.hwndHex)" } catch { Write-Result 'hex_case' $false $_.Exception.Message }

$tmp3 = Join-Path $ArtifactRoot 'missing.txt'
@('  CHILD pid=5812 class="Chrome_RenderWidgetHostHWND" visible=1 parent=0x400C2') | Set-Content $tmp3 -Encoding UTF8
Expect-Reject 'missing_hwnd_rejected' { & $finder -DumpPath $tmp3 }

$tmp4 = Join-Path $ArtifactRoot 'ambiguous.txt'
@(
  '  CHILD hwnd=0x202A0 pid=1868 class="Shell DocObject View" visible=1 parent=0x10298'
  '  CHILD hwnd=0x400C2 pid=5812 class="Chrome_WidgetWin_1" visible=1 parent=0x202A0'
  '  CHILD hwnd=0x20302 pid=5812 class="Chrome_RenderWidgetHostHWND" visible=1 parent=0x400C2'
  '  CHILD hwnd=0x20303 pid=5812 class="Chrome_RenderWidgetHostHWND" visible=1 parent=0x400C2'
  '  CHILD hwnd=0x202A2 pid=1868 class="Internet Explorer_Server" visible=1 parent=0x202A0'
) | Set-Content $tmp4 -Encoding UTF8
Expect-Reject 'ambiguous_rejected' { & $finder -DumpPath $tmp4 }

$tmp5 = Join-Path $ArtifactRoot 'trident_only.txt'
@(
  '  CHILD hwnd=0x202A0 pid=1868 class="Shell DocObject View" visible=1 parent=0x10298'
  '  CHILD hwnd=0x202A2 pid=1868 class="Internet Explorer_Server" visible=1 parent=0x202A0'
) | Set-Content $tmp5 -Encoding UTF8
Expect-Reject 'trident_only_rejected' { & $finder -DumpPath $tmp5 }

$tmp6 = Join-Path $ArtifactRoot 'badhex.txt'
@(
  '  CHILD hwnd=0xZZZZ pid=1868 class="Shell DocObject View" visible=1 parent=0x10298'
  '  CHILD hwnd=0x400C2 pid=5812 class="Chrome_WidgetWin_1" visible=1 parent=0x202A0'
  '  CHILD hwnd=0xZZZZ pid=5812 class="Chrome_RenderWidgetHostHWND" visible=1 parent=0x400C2'
) | Set-Content $tmp6 -Encoding UTF8
Expect-Reject 'malformed_hex_rejected' { & $finder -DumpPath $tmp6 }

$tmp7 = Join-Path $ArtifactRoot 'duplicate.txt'
@(
  '  CHILD hwnd=0x202A0 pid=1868 class="Shell DocObject View" visible=1 parent=0x10298'
  '  CHILD hwnd=0x400C2 pid=5812 class="Chrome_WidgetWin_1" visible=1 parent=0x202A0'
  '  CHILD hwnd=0x20302 pid=5812 class="Chrome_RenderWidgetHostHWND" visible=1 parent=0x400C2'
  '  CHILD hwnd=0x20302 pid=5812 class="Chrome_RenderWidgetHostHWND" visible=1 parent=0x400C2'
) | Set-Content $tmp7 -Encoding UTF8
try { $j = & $finder -DumpPath $tmp7 | ConvertFrom-Json; Write-Result 'duplicate_same_hwnd_deduped' ([int64]$j.hwnd -eq 0x20302) "hwnd=$($j.hwndHex)" } catch { Write-Result 'duplicate_same_hwnd_deduped' $false $_.Exception.Message }

$failed = @($results.GetEnumerator() | Where-Object { -not $_.Value.ok })
if ($failed.Count -gt 0) { Write-Result 'OVERALL' $false ("failed=" + ($failed.Key -join ',')); exit 1 }
Write-Result 'OVERALL' $true 'all checks passed'; exit 0
