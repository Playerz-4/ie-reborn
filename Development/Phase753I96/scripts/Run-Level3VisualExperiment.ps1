param(
  [string]$TestId = 'l3-visual-20261230',
  [string]$Url = 'http://127.0.0.1:31337/phase753-level2/l3-visual-20261230',
  [string]$HostExe,
  [string]$AgentExe,
  [string]$IeExe = 'C:\Program Files\Internet Explorer\iexplore.exe',
  [string]$ArtifactDir = (Join-Path (Get-Location) 'artifact'),
  [switch]$PreflightOnly
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $ArtifactDir | Out-Null
$timeline = Join-Path $ArtifactDir 'timeline.txt'
$preflightResult = Join-Path $ArtifactDir 'harness_preflight.json'
function Log($msg){ $line = "$(Get-Date -Format o) $msg"; $line | Tee-Object -FilePath $timeline -Append | Out-Host }
function Write-PreflightResult([hashtable]$obj) {
  $obj | ConvertTo-Json -Depth 6 | Set-Content -Path $preflightResult -Encoding UTF8
  Log "preflight_result=$preflightResult"
}
function Wait-Pattern([string]$file,[string]$pattern,[int]$sec){ $d=(Get-Date).AddSeconds($sec); while((Get-Date)-lt $d){ if(Test-Path $file){ $m=Select-String -Path $file -Pattern $pattern -SimpleMatch -ErrorAction SilentlyContinue | Select-Object -First 1; if($m){ return $m.Line } } Start-Sleep -Milliseconds 500 } return $null }
function Save-Screenshot([string]$name){
  try {
    Add-Type -AssemblyName System.Windows.Forms
    Add-Type -AssemblyName System.Drawing
    $bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $bmp = New-Object System.Drawing.Bitmap $bounds.Width, $bounds.Height
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($bounds.Location, [System.Drawing.Point]::Empty, $bounds.Size)
    $shot = Join-Path $ArtifactDir $name
    $bmp.Save($shot, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
    Log "screenshot=$shot"
  } catch { Log "screenshot_error=$name $_" }
}
function Dump-Windows([string]$path){
  try {
    Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
using System.Collections.Generic;
public static class W32Dump {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr h, EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern IntPtr GetParent(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsChild(IntPtr parent, IntPtr child);
  [DllImport("user32.dll")] public static extern IntPtr GetAncestor(IntPtr h, uint gaFlags);
  [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr h, int nIndex);
  [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left,Top,Right,Bottom; }
  public static string ClassOf(IntPtr h){ var sb=new StringBuilder(256); GetClassName(h,sb,sb.Capacity); return sb.ToString(); }
  public static List<string> DumpAll(){
    var lines=new List<string>();
    EnumWindows((h,l)=>{
      uint pid=0; GetWindowThreadProcessId(h,out pid);
      RECT wr; RECT cr; GetWindowRect(h,out wr); GetClientRect(h,out cr);
      var cls=ClassOf(h); var vis=IsWindowVisible(h);
      var parent=GetParent(h);
      lines.Add(string.Format("TOP hwnd=0x{0:X} pid={1} class=\"{2}\" visible={3} wr={4},{5},{6},{7} client={8}x{9} parent=0x{10:X} style=0x{11:X8}",
        h.ToInt64(), pid, cls, vis?1:0, wr.Left,wr.Top,wr.Right,wr.Bottom, cr.Right-cr.Left, cr.Bottom-cr.Top, parent.ToInt64(), GetWindowLong(h,-16)));
      IntPtr top=h;
      EnumChildWindows(h,(c,ll)=>{
        uint cpid=0; GetWindowThreadProcessId(c,out cpid);
        RECT cwr; RECT ccr; GetWindowRect(c,out cwr); GetClientRect(c,out ccr);
        var ccls=ClassOf(c); var cvis=IsWindowVisible(c);
        var cpar=GetParent(c);
        lines.Add(string.Format("  CHILD hwnd=0x{0:X} pid={1} class=\"{2}\" visible={3} wr={4},{5},{6},{7} client={8}x{9} parent=0x{10:X} is_child_of_top={11} style=0x{12:X8}",
          c.ToInt64(), cpid, ccls, cvis?1:0, cwr.Left,cwr.Top,cwr.Right,cwr.Bottom, ccr.Right-ccr.Left, ccr.Bottom-ccr.Top, cpar.ToInt64(), IsChild(top,c)?1:0, GetWindowLong(c,-16)));
        return true;
      }, IntPtr.Zero);
      return true;
    }, IntPtr.Zero);
    return lines;
  }
}
"@ -ErrorAction SilentlyContinue
    [W32Dump]::DumpAll() | Set-Content -Path $path -Encoding UTF8
    Log "window_dump=$path"
  } catch { Log "window_dump_error=$_"; $_ | Out-String | Set-Content -Path $path -Encoding UTF8 }
}

Log "STAGE=PREFLIGHT_STARTED"
Log "start test_id=$TestId url=$Url preflight_only=$([bool]$PreflightOnly)"
Log "host_exe=$HostExe"; Log "agent_exe=$AgentExe"; Log "ie_exe=$IeExe"

$lpacScript = Join-Path $PSScriptRoot 'Apply-CefRuntimeLpAc.ps1'
$endpointScript = Join-Path $PSScriptRoot 'Start-Level2LoopbackEndpoint.ps1'
$hwndHelper = Join-Path $PSScriptRoot 'Find-CefRenderWidgetHwnd.ps1'
$shutdownEventName = "Local\IERebornPhase753I96HostShutdown_${PID}_$([Guid]::NewGuid().ToString('N'))"
Log "shutdown_event_name=$shutdownEventName"
Log "STAGE=SHUTDOWN_EVENT_NAME_CREATED"

$preflight = [ordered]@{
  ok = $true
  preflightOnly = [bool]$PreflightOnly
  testId = $TestId
  url = $Url
  hostExe = $HostExe
  agentExe = $AgentExe
  ieExe = $IeExe
  artifactDir = $ArtifactDir
  lpacScript = $lpacScript
  endpointScript = $endpointScript
  hwndHelper = $hwndHelper
  shutdownEventName = $shutdownEventName
  checks = [ordered]@{}
  errors = @()
}
try {
  $preflight.checks.testIdValid = [bool]($TestId -match '^[A-Za-z0-9._-]+$')
  $preflight.checks.urlValid = [bool]($Url -match '^http://127\.0\.0\.1:\d+/')
  $preflight.checks.hostExePresent = [bool](Test-Path -LiteralPath $HostExe)
  $preflight.checks.agentExePresent = [bool](Test-Path -LiteralPath $AgentExe)
  $preflight.checks.ieExePresent = [bool](Test-Path -LiteralPath $IeExe)
  $preflight.checks.lpacScriptPresent = [bool](Test-Path -LiteralPath $lpacScript)
  $preflight.checks.endpointScriptPresent = [bool](Test-Path -LiteralPath $endpointScript)
  $preflight.checks.hwndHelperPresent = [bool](Test-Path -LiteralPath $hwndHelper)
  $preflight.checks.artifactDirExists = [bool](Test-Path -LiteralPath $ArtifactDir)
  $preflight.checks.shutdownEventNameNonEmpty = [bool](-not [string]::IsNullOrWhiteSpace($shutdownEventName))
  $preflight.checks.shutdownEventNameHasPid = $shutdownEventName.Contains("${PID}_")
  $preflight.checks.shutdownEventNameFormat = [bool]($shutdownEventName -match '^Local\\IERebornPhase753I96HostShutdown_\d+_[a-f0-9]{32}$')
  foreach ($k in @($preflight.checks.Keys)) { if (-not $preflight.checks[$k]) { $preflight.ok = $false; $preflight.errors += "check_failed:$k" } }
} catch {
  $preflight.ok = $false
  $preflight.errors += "preflight_exception:$($_.Exception.Message)"
}
Write-PreflightResult $preflight
if (-not $preflight.ok) {
  Log "STAGE=PREFLIGHT_FAILED"
  throw "Harness preflight failed: $($preflight.errors -join ',')"
}
Log "STAGE=PREFLIGHT_COMPLETED"
Log "STAGE=ARTIFACT_DIRECTORY_READY"

if ($PreflightOnly) {
  Log "STAGE=PREFLIGHT_ONLY_EXIT"
  Write-Output "HARNESS_PREFLIGHT_OK"
  exit 0
}

Log "STAGE=RUNTIME_LAUNCH_PENDING"
# Blocker B: artifact download/copy drops NTFS ACLs set by CEF SET_LPAC_ACLS at build time.
# Reapply narrow LPAC RX ACL on the staged runtime dir before launching sandboxed CEF host.
if (-not (Test-Path -LiteralPath $lpacScript)) { throw "Missing LPAC ACL helper: $lpacScript" }
$runtimeDir = Split-Path -Parent $HostExe
Log "apply_lpac_acl_runtime_dir=$runtimeDir"
& pwsh -NoProfile -ExecutionPolicy Bypass -File $lpacScript -RuntimeDir $runtimeDir
if ($LASTEXITCODE -ne 0) { throw "Apply-CefRuntimeLpAc.ps1 failed with exit code $LASTEXITCODE" }
Log "apply_lpac_acl=ok"

# start loopback
$endpointScript = Join-Path $PSScriptRoot 'Start-Level2LoopbackEndpoint.ps1'
$servedLog = Join-Path $ArtifactDir 'level2-loopback-served.log'
$endpoint = Start-Process -FilePath 'powershell.exe' -ArgumentList @('-NoProfile','-ExecutionPolicy','Bypass','-File',$endpointScript,'-TestId',$TestId,'-Port','31337','-EvidenceFile',$servedLog,'-MaxRequests','100') -PassThru -RedirectStandardOutput (Join-Path $ArtifactDir 'endpoint.log') -RedirectStandardError (Join-Path $ArtifactDir 'endpoint.err.log')
$ready = Wait-Pattern (Join-Path $ArtifactDir 'endpoint.log') 'LEVEL2_LOOPBACK_READY' 20
Log "endpoint_pid=$($endpoint.Id) ready=$([bool]$ready)"

# start host (embedded)
$hostOut = Join-Path $ArtifactDir 'host.log'; $hostErr = Join-Path $ArtifactDir 'host.err.log'
# Reuse preflight-generated shutdown event name so preflight JSON and runtime match.
$shutdownEvent = [System.Threading.EventWaitHandle]::new($false, [System.Threading.EventResetMode]::ManualReset, $shutdownEventName)
$hostProc = Start-Process -FilePath $HostExe -ArgumentList @('--embedded-host','--shutdown-event',$shutdownEventName) -PassThru -RedirectStandardOutput $hostOut -RedirectStandardError $hostErr
Log "host_pid=$($hostProc.Id) shutdown_event=$shutdownEventName"
$hostReady = Wait-Pattern $hostErr 'HOST_READY' 60
Log "host_ready=$([bool]$hostReady)"; if($hostReady){ Log $hostReady }

# start agent
$agentOut = Join-Path $ArtifactDir 'agent.log'; $agentErr = Join-Path $ArtifactDir 'agent.err.log'
$agentRunLog = Join-Path $ArtifactDir 'agent-run.log'
$bootstrap = Join-Path $env:LOCALAPPDATA 'IE-Reborn\ipc_bootstrap_v1.bin'
$agent = Start-Process -FilePath $AgentExe -ArgumentList @('--bootstrap',$bootstrap,'--duration-ms','180000','--log',$agentRunLog,'--shutdown-event',$shutdownEventName) -PassThru -RedirectStandardOutput $agentOut -RedirectStandardError $agentErr
Log "agent_pid=$($agent.Id)"
$agentReady = Wait-Pattern $agentRunLog 'IPC_SESSION_READY' 60
Log "agent_session_ready=$([bool]$agentReady)"; if($agentReady){ Log $agentReady }

# launch IE
$ie = Start-Process -FilePath $IeExe -ArgumentList 'about:blank' -PassThru
Log "ie_pid=$($ie.Id) ie_path=$IeExe"
$adv = Wait-Pattern $agentRunLog 'EVENT_ADVISE_SUCCESS' 60
Log "agent_advise=$([bool]$adv)"; if($adv){ Log $adv }
Start-Sleep -Seconds 5

# navigate via Shell.Application (one top-level navigation)
try {
  $shell = New-Object -ComObject Shell.Application
  $win = $null
  for($i=0;$i -lt 30 -and -not $win;$i++){ foreach($w in @($shell.Windows())){ try { if([int]$w.HWND -ne 0){ $win=$w; break } } catch {} } if(-not $win){ Start-Sleep -Milliseconds 500 } }
  if($win){
    Log "shellwindow_hwnd=$([int]$win.HWND) url=$($win.LocationURL)"
    $win.Navigate($Url)
    Log "single_navigate2=sent url=$Url"
  } else { Log "shellwindow_not_found" }
} catch { Log "navigate_error=$_" }

$load = Wait-Pattern $hostOut 'OnLoadEnd' 90
Log "cef_onloadend_seen=$([bool]$load)"; if($load){ Log $load }
Start-Sleep -Seconds 5

Dump-Windows (Join-Path $ArtifactDir 'windows-before-resize.txt')
Save-Screenshot 'screenshot-normal.png'

# Best-effort resize/maximize of genuine IE top-level window for evidence.
try {
  $shell = New-Object -ComObject Shell.Application
  $win = $null
  foreach($w in @($shell.Windows())){ try { if([int]$w.HWND -ne 0){ $win=$w; break } } catch {} }
  if($win){
    Add-Type @"
using System; using System.Runtime.InteropServices;
public static class W32Act {
  [DllImport("user32.dll")] public static extern bool ShowWindowAsync(IntPtr hWnd, int nCmdShow);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr hWnd, int X, int Y, int nWidth, int nHeight, bool bRepaint);
}
"@ -ErrorAction SilentlyContinue
    $hwnd = [IntPtr]::new([int]$win.HWND)
    [W32Act]::ShowWindowAsync($hwnd, 3) | Out-Null # SW_MAXIMIZE
    Log "ie_maximize_requested hwnd=$($win.HWND)"
    Start-Sleep -Seconds 4
    Dump-Windows (Join-Path $ArtifactDir 'windows-maximized.txt')
    Save-Screenshot 'screenshot-maximized.png'
    [W32Act]::ShowWindowAsync($hwnd, 9) | Out-Null # SW_RESTORE
    Start-Sleep -Seconds 2
    Dump-Windows (Join-Path $ArtifactDir 'windows-restored.txt')
    Save-Screenshot 'screenshot-restored.png'
  } else {
    Log "resize_skipped=no_shell_window"
  }
} catch { Log "resize_error=$_" }

# B2/B3: deterministic interaction/focus attempt (best effort; evidence is page-side callbacks in endpoint log).
try {
  Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class W32Input {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
  [DllImport("user32.dll")] public static extern bool SetFocus(IntPtr hWnd);
  [DllImport("user32.dll")] public static extern bool ShowWindowAsync(IntPtr hWnd, int nCmdShow);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int X, int Y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint dwFlags, uint dx, uint dy, uint dwData, UIntPtr dwExtraInfo);
  [DllImport("user32.dll")] public static extern uint SendInput(uint nInputs, INPUT[] pInputs, int cbSize);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left; public int Top; public int Right; public int Bottom; }
  [StructLayout(LayoutKind.Sequential)] public struct INPUT { public uint type; public InputUnion U; }
  [StructLayout(LayoutKind.Explicit)] public struct InputUnion { [FieldOffset(0)] public MOUSEINPUT mi; [FieldOffset(0)] public KEYBDINPUT ki; }
  [StructLayout(LayoutKind.Sequential)] public struct MOUSEINPUT { public int dx; public int dy; public uint mouseData; public uint dwFlags; public uint time; public UIntPtr dwExtraInfo; }
  [StructLayout(LayoutKind.Sequential)] public struct KEYBDINPUT { public ushort wVk; public ushort wScan; public uint dwFlags; public uint time; public UIntPtr dwExtraInfo; }
  public const uint INPUT_KEYBOARD = 1;
  public const uint KEYEVENTF_KEYUP = 2;
  public const uint MOUSEEVENTF_LEFTDOWN = 0x0002;
  public const uint MOUSEEVENTF_LEFTUP = 0x0004;
  public static void ClickScreen(int x, int y) {
    SetCursorPos(x, y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, UIntPtr.Zero);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, UIntPtr.Zero);
  }
  public static void Key(ushort vk) {
    INPUT[] inputs = new INPUT[2];
    inputs[0].type = INPUT_KEYBOARD; inputs[0].U.ki.wVk = vk;
    inputs[1].type = INPUT_KEYBOARD; inputs[1].U.ki.wVk = vk; inputs[1].U.ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput((uint)inputs.Length, inputs, Marshal.SizeOf(typeof(INPUT)));
  }
  public static void Text(string s) {
    foreach (char c in s) {
      INPUT[] inputs = new INPUT[2];
      inputs[0].type = INPUT_KEYBOARD; inputs[0].U.ki.wVk = 0; inputs[0].U.ki.wScan = (ushort)c; inputs[0].U.ki.dwFlags = 0x0004; // KEYEVENTF_UNICODE
      inputs[1].type = INPUT_KEYBOARD; inputs[1].U.ki.wVk = 0; inputs[1].U.ki.wScan = (ushort)c; inputs[1].U.ki.dwFlags = 0x0004 | 0x0002;
      SendInput((uint)inputs.Length, inputs, Marshal.SizeOf(typeof(INPUT)));
    }
  }
  public static void KeyDown(ushort vk) { INPUT[] i = new INPUT[1]; i[0].type = INPUT_KEYBOARD; i[0].U.ki.wVk = vk; SendInput(1, i, Marshal.SizeOf(typeof(INPUT))); }
  public static void KeyUp(ushort vk) { INPUT[] i = new INPUT[1]; i[0].type = INPUT_KEYBOARD; i[0].U.ki.wVk = vk; i[0].U.ki.dwFlags = KEYEVENTF_KEYUP; SendInput(1, i, Marshal.SizeOf(typeof(INPUT))); }
  [DllImport("user32.dll")] public static extern short VkKeyScan(char ch);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
  public const uint WM_KEYDOWN = 0x0100;
  public const uint WM_KEYUP = 0x0101;
  public const uint WM_CHAR = 0x0102;
  public static void PostText(IntPtr hwnd, string s) {
    foreach (char c in s) { PostMessage(hwnd, WM_CHAR, (IntPtr)c, IntPtr.Zero); }
  }
  public static void PostKey(IntPtr hwnd, ushort vk) {
    PostMessage(hwnd, WM_KEYDOWN, (IntPtr)vk, IntPtr.Zero);
    PostMessage(hwnd, WM_KEYUP, (IntPtr)vk, IntPtr.Zero);
  }
}
"@ -ErrorAction SilentlyContinue

  $dumpPath = Join-Path $ArtifactDir 'windows-before-resize.txt'
  $cefHwnd = 0
  $cefHwndInfo = $null
  if (Test-Path $dumpPath) {
    $finder = Join-Path $PSScriptRoot 'Find-CefRenderWidgetHwnd.ps1'
    if (Test-Path $finder) {
      try {
        $cefHwndInfo = & $finder -DumpPath $dumpPath | ConvertFrom-Json
        $cefHwnd = [int64]$cefHwndInfo.hwnd
        Log "interaction_cef_hwnd=$($cefHwndInfo.hwndHex) class=$($cefHwndInfo.class) pid=$($cefHwndInfo.pid) host=$($cefHwndInfo.cefHostHwnd)"
      } catch { Log "interaction_cef_hwnd_error=$($_.Exception.Message)" }
    } else {
      $m = Select-String -Path $dumpPath -Pattern 'hwnd=0x([0-9A-Fa-f]+).*?class="Chrome_RenderWidgetHostHWND"' | Select-Object -First 1
      if ($m) { $cefHwnd = [Convert]::ToInt64($m.Matches[0].Groups[1].Value, 16) }
      Log "interaction_cef_hwnd=0x$($cefHwnd.ToString('X'))"
    }
  } else {
    Log "interaction_cef_hwnd=0x0"
  }
  if ($cefHwnd -ne 0) {
    $r = New-Object W32Input+RECT
    [void][W32Input]::GetWindowRect([IntPtr]$cefHwnd, [ref]$r)
    $inputX = $r.Left + [int](($r.Right - $r.Left) * 0.35)
    $inputY = $r.Top + [int](($r.Bottom - $r.Top) * 0.45)
    $btnX = $r.Left + [int](($r.Right - $r.Left) * 0.12)
    $btnY = $r.Top + [int](($r.Bottom - $r.Top) * 0.58)
    Log "interaction_input_point=$inputX,$inputY button_point=$btnX,$btnY rect=$($r.Left),$($r.Top),$($r.Right),$($r.Bottom)"
    function Wait-Level3Event([string]$pattern, [int]$timeoutMs = 5000, [int]$minCount = 1) {
      $deadline = (Get-Date).AddMilliseconds($timeoutMs)
      while ((Get-Date) -lt $deadline) {
        if (Test-Path $servedLog) {
          $m = @(Select-String -Path $servedLog -Pattern $pattern)
          if ($m.Count -ge $minCount) { return $m[$m.Count - 1].Line }
        }
        Start-Sleep -Milliseconds 200
      }
      return $null
    }
    # Focus IE frame (foreground) then click the CEF input. Use a single input method (SendInput) to avoid double-delivery.
    try { $shell = New-Object -ComObject Shell.Application; foreach($w in @($shell.Windows())){ try { if([int]$w.HWND -eq [int]$ie.HWND){ [W32Input]::SetForegroundWindow([IntPtr]::new([int]$w.HWND)) | Out-Null; break } } catch {} } } catch {}
    Start-Sleep -Milliseconds 300
    Log "interaction_focus_requested=ie_frame_then_cef_input hwnd=0x$($cefHwnd.ToString('X'))"
    [W32Input]::ClickScreen($inputX, $inputY)
    $focusLine = Wait-Level3Event -pattern 'kind=focus&target=inp' -timeoutMs 5000
    Log "interaction_focus_acquired=$([bool]$focusLine)"
    if ($focusLine) { Log "interaction_focus_event=$focusLine" }
    # Type L3OK using SendInput KEYEVENTF_UNICODE only (do not mix with WM_CHAR posting).
    [W32Input]::Text('L3OK')
    $inputLine = Wait-Level3Event -pattern 'kind=input&target=inp.*value=L3OK' -timeoutMs 5000
    Log "interaction_text_dispatched=L3OK"
    Log "interaction_input_observed=$([bool]$inputLine)"
    if ($inputLine) { Log "interaction_input_event=$inputLine" }
    # Tab navigation (single SendInput VK_TAB) - verify keydown/focus transition.
    [W32Input]::Key(0x09) # TAB
    $tabLine = Wait-Level3Event -pattern 'kind=keydown&target=inp&key=Tab' -timeoutMs 3000
    Log "interaction_tab_dispatched=True"
    Log "interaction_tab_keydown_observed=$([bool]$tabLine)"
    if ($tabLine) { Log "interaction_tab_event=$tabLine" }
    # Click button to capture resulting value/marker (evidence of actual field value).
    [W32Input]::ClickScreen($btnX, $btnY)
    $clickLine = Wait-Level3Event -pattern 'kind=click&target=btn' -timeoutMs 5000
    Log "interaction_click_observed=$([bool]$clickLine)"
    if ($clickLine) { Log "interaction_click_event=$clickLine" }
    # Focus return: click input again and verify focus callback.
    [W32Input]::ClickScreen($inputX, $inputY)
    $focusReturn = Wait-Level3Event -pattern 'kind=focus&target=inp' -timeoutMs 5000 -minCount 2
    Log "interaction_focus_return_observed=$([bool]$focusReturn)"
    Log "interaction_actions_sent=click_input,unicode_type_L3OK,tab,click_button,click_input_return"
  } else {
    Log "interaction_skipped=no_cef_hwnd"
  }
} catch { Log "interaction_error=$_" }

# B1: machine-readable visual proof (pixel sampling) - not a substitute for human screenshot review.
try {
  $visual = [ordered]@{ normal=@{}; maximized=@{}; restored=@{} }
  Add-Type -AssemblyName System.Drawing
  foreach($state in @('normal','maximized','restored')){
    $img = Join-Path $ArtifactDir ("screenshot-$state.png")
    if (-not (Test-Path $img)) { $visual[$state] = @{ exists=$false }; continue }
    $bmp = [System.Drawing.Bitmap]::FromFile($img)
    $blue=$false;$green=$false;$white=$false;$light=$false
    for($y=[int]($bmp.Height*0.15); $y -lt [int]($bmp.Height*0.90); $y+=10){
      for($x=[int]($bmp.Width*0.05); $x -lt [int]($bmp.Width*0.95); $x+=10){
        $p=$bmp.GetPixel($x,$y); $r=$p.R;$g=$p.G;$b=$p.B
        if([Math]::Abs($r-43) -lt 30 -and [Math]::Abs($g-108) -lt 30 -and [Math]::Abs($b-176) -lt 30){ $blue=$true }
        if($r -lt 60 -and $g -gt 70 -and $g -lt 150 -and $b -lt 90){ $green=$true }
        if($r -gt 245 -and $g -gt 245 -and $b -gt 245){ $white=$true }
        if($r -gt 235 -and $g -gt 240 -and $b -gt 245 -and $r -lt 250 -and $g -lt 252 -and $b -lt 255){ $light=$true }
      }
    }
    $w=$bmp.Width; $h=$bmp.Height
    $bmp.Dispose()
    $visual[$state] = @{ exists=$true; width=$w; height=$h; blueBorder=$blue; greenMarker=$green; whiteCard=$white; lightBg=$light; pagePaletteLikely=($blue -and $green -and $white -and $light) }
  }
  $visual | ConvertTo-Json -Depth 5 | Set-Content -Path (Join-Path $ArtifactDir 'visual_proof.json') -Encoding UTF8
  Log "visual_proof_written=$(Join-Path $ArtifactDir 'visual_proof.json')"
} catch { Log "visual_proof_error=$_" }

$summary = Join-Path $ArtifactDir 'level3_evidence_summary.txt'
$hostText = if(Test-Path $hostOut){ Get-Content $hostOut -Raw } else { '' }
$agentText = if(Test-Path (Join-Path $ArtifactDir 'agent-run.log')){ Get-Content (Join-Path $ArtifactDir 'agent-run.log') -Raw } elseif(Test-Path $agentOut){ Get-Content $agentOut -Raw } else { '' }
$served = if(Test-Path $servedLog){ Get-Content $servedLog -Raw } else { '' }
$bindRejected = $hostText -match 'BROWSER_BINDING_REJECTED'
$bindAccepted = (($hostText -match 'BROWSER_BINDING .*validated=1') -or ($hostText -match 'BROWSER_BINDING' -and -not $bindRejected))
$embeddedEvidence = ($hostText -match 'EMBEDDED_BROWSER_WINDOW' -or $hostText -match 'CEF_DISPATCH .*path=embedded_existing_browser')
$cefLoad = ($hostText -match 'OnLoadEnd' -and $hostText -match 'http_status=200')
$visualProofPath = Join-Path $ArtifactDir 'visual_proof.json'
$visualProofOk = $false
if (Test-Path $visualProofPath) {
  try {
    $vp = Get-Content $visualProofPath -Raw | ConvertFrom-Json
    $visualProofOk = [bool]($vp.normal.pagePaletteLikely -and $vp.maximized.pagePaletteLikely -and $vp.restored.pagePaletteLikely)
  } catch {}
}
$pageReady = [bool]($served -match 'EVENT .*kind=ready')
$pageFocus = [bool]($served -match 'EVENT .*kind=focus')
$pageInput = [bool]($served -match 'EVENT .*kind=input')
$pageClick = [bool]($served -match 'EVENT .*kind=click')
$pageKeydown = [bool]($served -match 'EVENT .*kind=keydown')
$checks = [ordered]@{
  host_ready = [bool]($hostText -match 'HOST_READY')
  agent_session = [bool]($agentText -match 'IPC_SESSION_READY')
  genuine_ie_verified = [bool]($agentText -match 'GENUINE_IE_VERIFIED')
  event_advise = [bool]($agentText -match 'EVENT_ADVISE_SUCCESS')
  window_hierarchy_logged = [bool]($agentText -match 'IE_WINDOW_HIERARCHY')
  bind_sent = [bool]($agentText -match 'BrowserInstanceBind')
  bind_rejected = [bool]$bindRejected
  bind_accepted = [bool]$bindAccepted
  embedded_browser_window_evidence = [bool]$embeddedEvidence
  cef_dispatch = [bool]($hostText -match 'CEF_DISPATCH')
  cef_on_load_end_200 = [bool]$cefLoad
  loopback_served = [bool]($served -match 'SERVED .*status=200')
  sandbox_on = [bool]($hostText -match 'sandbox=1')
  screenshot_normal = Test-Path (Join-Path $ArtifactDir 'screenshot-normal.png')
  screenshot_maximized = Test-Path (Join-Path $ArtifactDir 'screenshot-maximized.png')
  screenshot_restored = Test-Path (Join-Path $ArtifactDir 'screenshot-restored.png')
  windows_restored_dump = Test-Path (Join-Path $ArtifactDir 'windows-restored.txt')
  host_onbeforeclose_seen = [bool]($hostText -match 'OnBeforeClose')
  agent_heartbeat_or_session_stable = [bool](($agentText -match 'IPC_SESSION_READY') -and -not ($agentText -match 'IPC_DISCONNECTED'))
  visual_proof_palette = [bool]$visualProofOk
  page_event_ready = [bool]$pageReady
  page_event_focus = [bool]$pageFocus
  page_event_input = [bool]$pageInput
  page_event_keydown = [bool]$pageKeydown
  page_event_click = [bool]$pageClick
}
# Category verdicts: PASS/FAIL/INCONCLUSIVE. No PASS without direct evidence.
$cat = [ordered]@{}
$cat.genuine_ie = if ($checks.genuine_ie_verified) { 'PASS' } else { 'FAIL' }
$cat.lcie_binding = if ($checks.bind_accepted) { 'PASS' } elseif ($checks.bind_rejected) { 'FAIL' } elseif ($checks.bind_sent) { 'INCONCLUSIVE' } else { 'FAIL' }
$cat.binding_validation = if ($checks.bind_accepted) { 'PASS' } elseif ($checks.bind_rejected) { 'FAIL' } else { 'INCONCLUSIVE' }
$cat.cef_creation = if ($checks.embedded_browser_window_evidence) { 'PASS' } elseif ($checks.bind_rejected) { 'FAIL' } else { 'INCONCLUSIVE' }
$cat.visual_embedding = if ($checks.visual_proof_palette -and $checks.screenshot_normal -and $checks.screenshot_maximized -and $checks.screenshot_restored) { 'INCONCLUSIVE' } else { 'FAIL' } # machine palette proof present but human screenshot review still required
$cat.navigation = if ($checks.cef_on_load_end_200 -and $checks.loopback_served) { 'PASS' } elseif ($checks.loopback_served -and -not $checks.cef_on_load_end_200) { 'FAIL' } else { 'INCONCLUSIVE' }
$cat.interaction = if ($checks.page_event_click -and ($checks.page_event_input -or $checks.page_event_keydown)) { 'INCONCLUSIVE' } elseif ($checks.page_event_ready) { 'INCONCLUSIVE' } else { 'INCONCLUSIVE' } # page-side callbacks required for PASS; harness alone cannot PASS
$cat.focus = if ($checks.page_event_focus -and $checks.page_event_keydown) { 'INCONCLUSIVE' } else { 'INCONCLUSIVE' } # explicit page-side focus+keyboard evidence required
$cat.resize = if ($checks.screenshot_maximized -and $checks.screenshot_restored -and $checks.windows_restored_dump) { 'INCONCLUSIVE' } else { 'FAIL' } # geometry + human visual review required
$cat.sandbox = if ($checks.sandbox_on) { 'PASS' } else { 'FAIL' }
$cat.ipc = if ($checks.agent_session -and $checks.host_ready) { 'PASS' } else { 'FAIL' }
$cat.shutdown = 'INCONCLUSIVE' # finalized after cleanup

$overall = 'LEVEL 3 INCONCLUSIVE'
if ($cat.Values -contains 'FAIL') { $overall = 'LEVEL 3 FAIL' }
$allPass = $true; foreach($v in $cat.Values){ if($v -ne 'PASS'){ $allPass=$false; break } }
if ($allPass) { $overall = 'LEVEL 3 PASS' }

"OVERALL=$overall" | Set-Content -Path $summary -Encoding UTF8
"" | Add-Content -Path $summary -Encoding UTF8
"== checks ==" | Add-Content -Path $summary -Encoding UTF8
$checks.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" } | Add-Content -Path $summary -Encoding UTF8
"" | Add-Content -Path $summary -Encoding UTF8
"== categories ==" | Add-Content -Path $summary -Encoding UTF8
$cat.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" } | Add-Content -Path $summary -Encoding UTF8
Get-Content $summary | Out-Host

Log "cleanup_begin"
$shutdownOk = $true
$ieGraceful = $false
$hostGraceful = $false
$agentExited = $false
# Request graceful host/agent shutdown first so agent releases COM/connection-point refs before IE close.
try {
  if ($shutdownEvent) { [void]$shutdownEvent.Set() }
  if ($agent -and -not $agent.HasExited) { $agent.WaitForExit(10000) | Out-Null }
  if ($hostProc -and -not $hostProc.HasExited) { $hostProc.WaitForExit(15000) | Out-Null }
} catch { $shutdownOk = $false }
# Close IE after agent has detached (avoids COM ref holding frame alive).
try {
  if ($ie -and -not $ie.HasExited) {
    # Close only the specific test IE frame. Prefer IWebBrowser2.Quit() (documented graceful close) then WM_CLOSE fallback.
    $ieFrameHwnd = [IntPtr]::Zero
    $ieQuitCalled = $false
    try {
      $shell = New-Object -ComObject Shell.Application
      foreach($w in @($shell.Windows())){
        try {
          $hwnd = [int]$w.HWND
          if ($hwnd -eq 0) { continue }
          # Match specific test window by stored $win HWND or by process id from window.
          $match = $false
          if ($win -and $hwnd -eq [int]$win.HWND) { $match = $true }
          if (-not $match -and $ie) {
            try { [uint32]$wpid = 0; [void][W32Input]::GetWindowThreadProcessId([IntPtr]::new($hwnd), [ref]$wpid); if ([int]$wpid -eq [int]$ie.Id) { $match = $true } } catch {}
          }
          if ($match) {
            $ieFrameHwnd = [IntPtr]::new($hwnd)
            try { $w.Quit(); $ieQuitCalled = $true; Log "ie_quit_called hwnd=$hwnd pid=$($ie.Id)" } catch { Log "ie_quit_error=$($_.Exception.Message)" }
            break
          }
        } catch {}
      }
    } catch { Log "ie_quit_enum_error=$($_.Exception.Message)" }
    if (-not $ieQuitCalled) {
      if ($ieFrameHwnd -eq [IntPtr]::Zero -and $win) { try { $ieFrameHwnd = [IntPtr]::new([int]$win.HWND) } catch {} }
      if ($ieFrameHwnd -ne [IntPtr]::Zero) {
        Add-Type -Namespace W32IE -Name Close -MemberDefinition '[DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);' -ErrorAction SilentlyContinue
        [W32IE.Close]::PostMessage($ieFrameHwnd, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
        Log "ie_wm_close_sent hwnd=$ieFrameHwnd"
      } else {
        # Last resort: CloseMainWindow targets only the specific process object we launched.
        $ie.CloseMainWindow() | Out-Null
        Log "ie_close_main_window_sent pid=$($ie.Id)"
      }
    }
    $ie.WaitForExit(10000) | Out-Null
  }
} catch { $shutdownOk = $false }
try { if($ie -and -not $ie.HasExited){ Stop-Process -Id $ie.Id -Force -ErrorAction SilentlyContinue; $shutdownOk = $false } else { $ieGraceful = $true } } catch {}
try { if($hostProc -and -not $hostProc.HasExited){ Stop-Process -Id $hostProc.Id -Force -ErrorAction SilentlyContinue; $shutdownOk = $false } else { $hostGraceful = $true } } catch {}
try { if($agent -and -not $agent.HasExited){ Stop-Process -Id $agent.Id -Force -ErrorAction SilentlyContinue; $shutdownOk = $false } else { $agentExited = $true } } catch {}
try { if($endpoint -and -not $endpoint.HasExited){ Stop-Process -Id $endpoint.Id -Force -ErrorAction SilentlyContinue } } catch {}
try { if ($shutdownEvent) { $shutdownEvent.Dispose() } } catch {}
Log "cleanup_done shutdown_clean=$shutdownOk ie_graceful=$ieGraceful host_graceful=$hostGraceful agent_exited=$agentExited"
# Re-read logs after shutdown so OnBeforeClose / AGENT_SHUTDOWN are captured.
$hostTextFinal = if(Test-Path $hostOut){ Get-Content $hostOut -Raw } else { '' }
$agentTextFinal = if(Test-Path (Join-Path $ArtifactDir 'agent-run.log')){ Get-Content (Join-Path $ArtifactDir 'agent-run.log') -Raw } elseif(Test-Path $agentOut){ Get-Content $agentOut -Raw } else { '' }
$finalOnBeforeClose = [bool]($hostTextFinal -match 'OnBeforeClose')
$finalAgentShutdown = [bool]($agentTextFinal -match 'AGENT_SHUTDOWN|SHUTDOWN_EVENT_SIGNALED')
$shutdownCategory = if ($shutdownOk -and $ieGraceful -and $hostGraceful -and $agentExited -and $finalOnBeforeClose) { 'PASS' } else { 'INCONCLUSIVE' }
Add-Content -Path $summary -Encoding UTF8 -Value ""
Add-Content -Path $summary -Encoding UTF8 -Value "ie_graceful=$ieGraceful"
Add-Content -Path $summary -Encoding UTF8 -Value "host_graceful=$hostGraceful"
Add-Content -Path $summary -Encoding UTF8 -Value "agent_exited=$agentExited"
Add-Content -Path $summary -Encoding UTF8 -Value "agent_shutdown_observed=$finalAgentShutdown"
Add-Content -Path $summary -Encoding UTF8 -Value "host_onbeforeclose_seen_final=$finalOnBeforeClose"
Add-Content -Path $summary -Encoding UTF8 -Value "shutdown_clean=$shutdownOk"
Add-Content -Path $summary -Encoding UTF8 -Value "shutdown_category=$shutdownCategory"
Add-Content -Path $summary -Encoding UTF8 -Value "NOTE: visual_embedding requires manual review of screenshots + HWND parent/child dumps + visual_proof.json. interaction/focus require page-side EVENT callbacks in level2-loopback-served.log. This harness does not dispatch or authorize the experiment."












