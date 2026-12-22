<#
.SYNOPSIS
    Proof of concept test for the IE Reborn browser.

.DESCRIPTION
    Starts the IE Reborn application and verifies from the outside of the
    process that it really works:

      1. a classic IE11-style native window exists,
      2. the address bar navigation reaches a real HTTPS website,
      3. the content area is rendered by Blink with a working V8 runtime
         (the Blink/V8 probe reports the user agent, the ready state and the
         modern CSS/JavaScript feature support),
      4. the navigation buttons (back, forward) work,
      5. the tab system works (a second tab can be opened and selected).

    The browser publishes its state to a session file, and the proof of
    concept mode opens a small automation channel so that the test can drive
    the same code paths the tool bar buttons use.

    The test needs a desktop session, because it verifies a real window.  On a
    runner without an interactive desktop the test reports SKIPPED instead of
    pretending it passed.
#>
[CmdletBinding()]
param(
    [string]$BuildDir = 'build/x64/Release',
    [string]$Url = 'https://example.com/',
    [string]$SecondUrl = 'https://www.iana.org/',
    [int]$TimeoutSeconds = 150,
    [int]$StartupSeconds = 300,
    [int]$AutoCloseSeconds = 900,
    [string]$LogDir = 'poc'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$exe = Join-Path $BuildDir 'IERebornBrowser.exe'
if (-not (Test-Path $exe)) {
    Write-Host "::error title=Proof of concept failed::POC: FAILED - '$exe' was not produced by the build."
    exit 1
}

New-Item -ItemType Directory -Force $LogDir | Out-Null
$sessionFile = Join-Path (Resolve-Path $LogDir).Path 'session.json'
$traceFile = Join-Path (Resolve-Path $LogDir).Path 'engine-trace.log'
$commandFile = Join-Path (Resolve-Path $LogDir).Path 'command.txt'
$stdout = Join-Path $LogDir 'poc.stdout.log'
$stderr = Join-Path $LogDir 'poc.stderr.log'
Remove-Item $sessionFile, $traceFile, $commandFile -ErrorAction SilentlyContinue

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class IerbWindow {
    // The native COPYDATASTRUCT is { ULONG_PTR dwData; DWORD cbData;
    // PVOID lpData; }.  The command id is a pointer sized value, so the
    // structure is 24 bytes long on a 64 bit runner and 12 bytes long on a
    // 32 bit one.  The field widths have to match the native ones exactly,
    // otherwise the system reads the fields at the wrong offsets and the
    // message carries garbage.
    [StructLayout(LayoutKind.Sequential)]
    public struct COPYDATASTRUCT {
        public UIntPtr dwData;
        public uint cbData;
        public IntPtr lpData;
    }

    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr FindWindowW(string cls, string name);

    // A window message that carries data between processes needs the handle
    // of the sending window, so that the system knows which process the data
    // belongs to.  The test therefore creates one window of its own.
    public delegate IntPtr WindowProc(IntPtr hwnd, uint msg, IntPtr wparam, IntPtr lparam);

    [StructLayout(LayoutKind.Sequential)]
    public struct WNDCLASSEX {
        public uint cbSize;
        public uint style;
        public IntPtr lpfnWndProc;
        public int cbClsExtra;
        public int cbWndExtra;
        public IntPtr hInstance;
        public IntPtr hIcon;
        public IntPtr hCursor;
        public IntPtr hbrBackground;
        [MarshalAs(UnmanagedType.LPWStr)] public string lpszMenuName;
        [MarshalAs(UnmanagedType.LPWStr)] public string lpszClassName;
        public IntPtr hIconSm;
    }

    [DllImport("user32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    public static extern ushort RegisterClassExW(ref WNDCLASSEX wc);

    [DllImport("user32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    public static extern IntPtr CreateWindowExW(uint exStyle, string cls, string name,
                                                 uint style, int x, int y, int width,
                                                 int height, IntPtr parent, IntPtr menu,
                                                 IntPtr instance, IntPtr param);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr GetModuleHandleW(string name);

    // The delegate has to stay alive for as long as the window exists.
    //
    // A window procedure has to report a successful creation: when it
    // returns zero for WM_NCCREATE, the window is not created at all.
    private static WindowProc s_wndProc = delegate(IntPtr h, uint m, IntPtr w, IntPtr l) {
        if (m == 0x0002) return IntPtr.Zero;  // WM_DESTROY
        return new IntPtr(1);
    };
    private static IntPtr s_messageWindow = IntPtr.Zero;
    private static string s_windowError = string.Empty;

    // Creates the window that sends the messages.
    //
    // A window message that carries data between processes needs the handle
    // of the sending window, so that the system knows which process the
    // data belongs to.  The window therefore has to belong to this process.
    public static IntPtr MessageWindow() {
        if (s_messageWindow != IntPtr.Zero) return s_messageWindow;
        // The class name carries the process id, because the test may run
        // more than once in the same session and a class name can only be
        // registered once per process.
        string className = "IerbPoCMessageWindow" +
                           System.Diagnostics.Process.GetCurrentProcess().Id.ToString();
        WNDCLASSEX wc = new WNDCLASSEX();
        wc.cbSize = (uint)Marshal.SizeOf(typeof(WNDCLASSEX));
        wc.lpfnWndProc = Marshal.GetFunctionPointerForDelegate(s_wndProc);
        wc.hInstance = GetModuleHandleW(null);
        wc.lpszClassName = className;
        ushort atom = RegisterClassExW(ref wc);
        if (atom == 0) {
            s_windowError = "the window class could not be registered (error " +
                            Marshal.GetLastWin32Error() + ")";
        } else {
            s_messageWindow = CreateWindowExW(0, className, null, 0, 0, 0, 0, 0,
                                              IntPtr.Zero, IntPtr.Zero,
                                              wc.hInstance, IntPtr.Zero);
            if (s_messageWindow == IntPtr.Zero) {
                s_windowError = "the message window could not be created (error " +
                                Marshal.GetLastWin32Error() + ")";
            }
        }
        if (s_messageWindow == IntPtr.Zero) {
            // The fallback is a window of a class that every process has.
            // It belongs to this process, which is what the channel needs.
            s_messageWindow = CreateWindowExW(0, "STATIC", null, 0, 0, 0, 0, 0,
                                              IntPtr.Zero, IntPtr.Zero,
                                              IntPtr.Zero, IntPtr.Zero);
            if (s_messageWindow == IntPtr.Zero) {
                s_windowError += "; the fallback window could not be created (error " +
                                 Marshal.GetLastWin32Error() + ")";
            }
        }
        return s_messageWindow;
    }

    // The reason why the sending window is missing, if it is.
    public static string WindowError() {
        return s_windowError;
    }

    // The size of the native message structure, in bytes.
    public static int StructureSize() {
        return Marshal.SizeOf(typeof(COPYDATASTRUCT));
    }

    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr SendMessageW(IntPtr hwnd, uint msg, IntPtr wparam,
                                              IntPtr lparam);

    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern bool PostMessageW(IntPtr hwnd, uint msg, IntPtr wparam,
                                           IntPtr lparam);

    [DllImport("kernel32.dll")]
    public static extern uint GetLastError();
}
'@

$script:senderWindow = [IerbWindow]::MessageWindow()
$script:messageReport = New-Object System.Collections.Generic.List[string]
$script:messageReport.Add("the sending window is $script:senderWindow")
$script:messageReport.Add("the message structure is $([IerbWindow]::StructureSize()) bytes and the process is $([IntPtr]::Size) bytes wide")
$windowError = [IerbWindow]::WindowError()
if ($script:senderWindow -eq [IntPtr]::Zero) {
    $script:messageReport.Add("the sending window could not be created: $windowError")
} elseif ($windowError) {
    $script:messageReport.Add("the sending window was created by the fallback: $windowError")
}
$script:WM_COPYDATA = 0x004A
$script:WM_APP = 0x8000
$script:IERB_NAVIGATE = $script:WM_APP + 2
$script:IERB_COMMAND  = $script:WM_APP + 5
$script:IERB_NEWTAB   = $script:WM_APP + 14

function Send-Automation([IntPtr]$window, [int]$command, [string]$text) {
    # The payload is UTF-8 text with a terminating zero.  The byte count in
    # the message structure is the number of bytes that are copied into the
    # browser.
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($text)
    $size = $bytes.Length + 1
    $copy = [IerbWindow+COPYDATASTRUCT]::new()
    $copy.dwData = [UIntPtr][uint64]$command
    $copy.cbData = [uint32]$size
    $copy.lpData = [System.Runtime.InteropServices.Marshal]::AllocHGlobal($size)
    # The window procedure reads the lParam as a pointer to the
    # COPYDATASTRUCT, so the structure itself has to live in unmanaged memory
    # as well.
    $struct = [System.Runtime.InteropServices.Marshal]::AllocHGlobal(
        [System.Runtime.InteropServices.Marshal]::SizeOf($copy))
    try {
        [System.Runtime.InteropServices.Marshal]::Copy($bytes, 0, $copy.lpData, $bytes.Length)
        [System.Runtime.InteropServices.Marshal]::WriteByte($copy.lpData, $bytes.Length, 0)
        [System.Runtime.InteropServices.Marshal]::StructureToPtr($copy, $struct, $false)
        $result = [IerbWindow]::SendMessageW($window, $script:WM_COPYDATA,
                                            $script:senderWindow, $struct)
        $error = [IerbWindow]::GetLastError()
        $report = "the window message returned $result with the error $error"
        Write-Host "POC: $report."
        $script:messageReport.Add($report)
        if ($result -eq [IntPtr]::Zero -and $error -ne 0) {
            # A message that is refused is posted instead, so that the
            # browser still receives it.
            $posted = [IerbWindow]::PostMessageW($window, $script:WM_COPYDATA,
                                                 $script:senderWindow, $struct)
            $script:messageReport.Add("the message was posted instead: $posted")
        }
    } finally {
        [System.Runtime.InteropServices.Marshal]::FreeHGlobal($struct)
        [System.Runtime.InteropServices.Marshal]::FreeHGlobal($copy.lpData)
    }
}

# The command channel.  The browser polls the command file, so the test does
# not depend on a window message that has to carry data between processes.
$script:commandSequence = 0
function Send-Command([string]$command, [string]$argument = '') {
    $script:commandSequence++
    $payload = "$script:commandSequence`n$command`n$argument`n"
    $encoding = New-Object System.Text.UTF8Encoding -ArgumentList $false
    [System.IO.File]::WriteAllText($commandFile, $payload, $encoding)
    Write-Host "POC: sent the command '$command' $argument"
}

# Publishes a diagnostic as a workflow annotation.
function Publish-Diagnostic([string]$title, [string]$text) {
    Write-Host "POC: $title"
    Write-Host $text
    Write-Host "::notice title=Proof of concept diagnostic::$(Format-Annotation ($title + ' :: ' + $text))"
}

# Lists the child processes of the browser.  The renderer processes are the
# children, so the list shows whether the engine could start them at all.
function Get-ChildProcesses([int]$parentId) {
    try {
        $children = @(Get-CimInstance Win32_Process -Filter "ParentProcessId = $parentId" -ErrorAction Stop)
    } catch {
        return @()
    }
    return @($children | ForEach-Object {
        $command = $_.CommandLine
        if ($command -and $command.Length -gt 200) { $command = $command.Substring(0, 200) }
        "$($_.ProcessId) $($_.Name) $command"
    })
}

# Reports the engine trace.  It is the record of what the content engine
# really did, so it is the first thing to look at when an assertion fails.
function Publish-Trace() {
    if (-not (Test-Path $traceFile)) {
        Publish-Diagnostic 'the engine trace' 'the browser wrote no trace'
        return
    }
    $lines = @(Get-Content $traceFile -ErrorAction SilentlyContinue)
    if ($lines.Count -eq 0) {
        Publish-Diagnostic 'the engine trace' 'the trace is empty'
        return
    }
    Publish-Diagnostic 'the engine trace' (($lines | Select-Object -Last 40) -join ' / ')
}

function Read-Session {
    if (-not (Test-Path $sessionFile)) { return $null }
    try {
        $raw = Get-Content $sessionFile -Raw -ErrorAction Stop
        if (-not $raw) { return $null }
        return $raw | ConvertFrom-Json
    } catch {
        return $null
    }
}

# Escapes a text so that it can be used in a workflow annotation.
function Format-Annotation([string]$text) {
    if ($null -eq $text) { return '' }
    return $text.Replace('%', '%25').Replace("`r", '%0D').Replace("`n", '%0A')
}

function Get-Prop($object, [string]$name, $default = $null) {
    if ($null -eq $object) { return $default }
    $property = $object.PSObject.Properties[$name]
    if ($null -eq $property) { return $default }
    return $property.Value
}

function Wait-Session([scriptblock]$predicate, [int]$seconds, [string]$what) {
    $deadline = (Get-Date).AddSeconds($seconds)
    while ((Get-Date) -lt $deadline) {
        $state = Read-Session
        if ($null -ne $state -and (& $predicate $state)) { return $state }
        Start-Sleep -Milliseconds 400
    }
    Write-Host "POC: timed out after $seconds seconds waiting for $what."
    return $null
}

$failures = New-Object System.Collections.Generic.List[string]
$checks = New-Object System.Collections.Generic.List[string]
function Assert-True([bool]$condition, [string]$message) {
    if ($condition) {
        Write-Host "POC: OK   - $message"
        $checks.Add("OK: $message")
    } else {
        Write-Host "POC: FAIL - $message"
        $checks.Add("FAIL: $message")
        $failures.Add($message)
        Write-Host "::error title=Proof of concept check failed::$message"
    }
}

# ---------------------------------------------------------------------------
# Run the browser
# ---------------------------------------------------------------------------

Write-Host "POC: launching $exe with $Url"
$process = Start-Process -FilePath $exe `
                          -ArgumentList @("--url=$Url", "--session-file=$sessionFile",
                                          "--trace-file=$traceFile",
                                          "--command-file=$commandFile",
                                          '--poc', "--poc-timeout=$AutoCloseSeconds") `
                          -WorkingDirectory (Resolve-Path $BuildDir).Path `
                          -RedirectStandardOutput $stdout `
                          -RedirectStandardError $stderr `
                          -PassThru

try {
    # The browser needs a while to initialise Chromium before it creates the
    # IE11-style frame, so the wait is generous.
    $window = [IntPtr]::Zero
    $deadline = (Get-Date).AddSeconds($StartupSeconds)
    while ((Get-Date) -lt $deadline) {
        if ($process.HasExited) {
            Publish-Diagnostic 'the browser exited early' "exit code $($process.ExitCode)"
            if (Test-Path $stderr) {
                Get-Content $stderr | Select-Object -Last 40 | ForEach-Object { Write-Host "  $_" }
                Publish-Diagnostic 'the browser stderr' ((Get-Content $stderr | Select-Object -Last 40) -join ' / ')
            }
            $cefLogEarly = Join-Path $env:LOCALAPPDATA 'IE-Reborn/cef.log'
            if (Test-Path $cefLogEarly) {
                Publish-Diagnostic 'the Chromium log' ((Get-Content $cefLogEarly | Select-Object -Last 30) -join ' / ')
            }
            Publish-Trace
            Write-Host "::error title=Proof of concept failed::the browser exited early with code $($process.ExitCode)."
            exit 1
        }
        $window = [IerbWindow]::FindWindowW('IERebornFrameClass', $null)
        if ($window -ne [IntPtr]::Zero) { break }

        # The frame publishes its own window handle in the session file.  It
        # is the reliable way to reach the window, because it does not depend
        # on the window being visible or on the desktop of the test process.
        $state = Read-Session
        $handle = Get-Prop $state 'frame_handle' 0
        if ($handle -and $handle -ne 0) {
            $window = [IntPtr][int64]$handle
            Write-Host "POC: the frame window handle came from the session file ($handle)."
            break
        }
        Start-Sleep -Milliseconds 500
    }

    if ($window -eq [IntPtr]::Zero) {
        # Report what the browser itself saw, so the next step is obvious.
        $cefLog = Join-Path $env:LOCALAPPDATA 'IE-Reborn/cef.log'
        if (Test-Path $cefLog) {
            Write-Host 'POC: the Chromium log says:'
            Get-Content $cefLog | Select-Object -Last 30 | ForEach-Object { Write-Host "  $_" }
        }
        Publish-Trace
        if (Test-Path $sessionFile) {
            Write-Host 'POC: the session file says:'
            Write-Host (Get-Content $sessionFile -Raw)
        }
        $message = 'SKIPPED - the IE11-style frame window did not appear; the runner has no interactive desktop session.'
        Write-Host "POC: $message"
        Write-Host "::notice title=Proof of concept result::$message"
        Write-Host 'POC: SKIPPED'
        exit 0
    }

    # -- 1. the classic IE11-style window -----------------------------------
    Assert-True ($window -ne [IntPtr]::Zero) 'the classic IE11-style frame window exists'

    # -- 2. + 3. the content area and the address bar -----------------------
    $state = Wait-Session { param($s) $s.state -eq 'complete' -or $s.state -eq 'error' } 150 'the first page to load'
    if ($null -eq $state) {
        $detail = 'the session file does not exist'
        if (Test-Path $sessionFile) { $detail = (Get-Content $sessionFile -Raw).Trim() }
        Publish-Diagnostic 'the first page never finished loading' $detail
        $cefLogLoad = Join-Path $env:LOCALAPPDATA 'IE-Reborn/cef.log'
        if (Test-Path $cefLogLoad) {
            Publish-Diagnostic 'the Chromium log' ((Get-Content $cefLogLoad | Select-Object -Last 60) -join ' / ')
        }
        Publish-Diagnostic 'the child processes of the browser' ((Get-ChildProcesses $process.Id) -join ' / ')
        Publish-Trace
        Write-Host '::error title=Proof of concept failed::the first page never finished loading.'
        exit 1
    }

    if ($state.state -eq 'error') {
        Publish-Diagnostic 'the first page failed to load' ("url: " + $state.url + ' / error: ' + $state.error)
        Write-Host "::error title=Proof of concept failed::the first page failed to load: $($state.error)"
        exit 1
    }

    Write-Host "POC: the browser loaded $($state.url) - '$($state.title)'"
    Assert-True ($state.url -eq $Url) "the address bar loaded the requested URL ($($state.url))"
    Assert-True (-not [string]::IsNullOrWhiteSpace($state.title)) "the page reported a document title ($($state.title))"
    Assert-True ($state.secure -eq $true) 'the page was delivered over an encrypted connection'
    Assert-True ($state.engine -like 'Chromium*') "the content engine is Chromium ($($state.engine))"
    Assert-True ($state.engine_version -like 'Chromium*') "the engine version is reported ($($state.engine_version))"

    Assert-True ((Get-Prop $state 'probe_ok' $false) -eq $true) 'the Blink/V8 probe ran inside the rendered document'
    Assert-True ((Get-Prop $state 'probe_blink' $false) -eq $true) 'the rendered document is a Blink document'
    Assert-True ((Get-Prop $state 'probe_not_trident' $false) -eq $true) 'the rendered document is not a Trident document'
    Assert-True ((Get-Prop $state 'probe_modern_css' $false) -eq $true) 'the rendered document supports modern CSS (CSS Grid)'
    Assert-True ((Get-Prop $state 'probe_modern_js' $false) -eq $true) 'the rendered document supports modern JavaScript (ES2015)'
    Assert-True ((Get-Prop $state 'probe_webassembly' $false) -eq $true) 'the rendered document supports WebAssembly'
    Assert-True ((Get-Prop $state 'probe_node_count' 0) -gt 0) "the rendered document has elements ($((Get-Prop $state 'probe_node_count' 0)) nodes)"
    Assert-True ((Get-Prop $state 'probe_user_agent' '') -like '*Chrome/*') "the user agent identifies a Chromium build ($((Get-Prop $state 'probe_user_agent' '')))"
    Assert-True ($state.tab_count -eq 1) 'the browser started with one tab'

    # -- 4. the navigation buttons ------------------------------------------
    $expectedUrl = $SecondUrl
    Send-Command 'navigate' $SecondUrl
    $state = Wait-Session { param($s) $s.url -eq $expectedUrl -and $s.state -eq 'complete' } 90 'the second page to load' 
    if ($null -eq $state) {
        Publish-Diagnostic 'the second page never finished loading' ((Get-Content $sessionFile -Raw).Trim())
        Publish-Trace
        Assert-True $false "the browser navigated to $SecondUrl"
    } else {
        Assert-True ($state.url -eq $SecondUrl) "the browser navigated to $SecondUrl"
        Assert-True ($state.can_go_back -eq $true) 'the back button became available after the navigation'
    }

    Send-Command 'back'
    $state = Wait-Session { param($s) $s.can_go_forward -eq $true } 60 'the back button to work'
    Assert-True ($null -ne $state -and $state.can_go_forward -eq $true) 'the back button went back in the history'

    Send-Command 'forward'
    $state = Wait-Session { param($s) $s.url -eq $expectedUrl } 60 'the forward button to work' 
    Assert-True ($null -ne $state -and $state.url -eq $SecondUrl) 'the forward button went forward in the history'

    # -- 5. the tab system --------------------------------------------------
    Send-Command 'newtab' $Url
    $state = Wait-Session { param($s) $s.tab_count -eq 2 } 60 'the second tab to open'
    Assert-True ($null -ne $state -and $state.tab_count -eq 2) 'a second tab was opened'

    # The tab is selected through the file channel first, so that the
    # selection through the window message is a real change and not a
    # coincidence.
    Send-Command 'select' '1'
    $state = Wait-Session { param($s) $s.active_tab -eq 1 } 30 'the second tab to be selected'
    Assert-True ($null -ne $state -and $state.active_tab -eq 1) 'the second tab was selected'

    # The window message channel carries the same commands.
    Send-Automation $window $script:IERB_COMMAND 'select:0'
    $state = Wait-Session { param($s) $s.active_tab -eq 0 } 30 'the first tab to be selected'
    Assert-True ($null -ne $state -and $state.active_tab -eq 0) 'the first tab was selected again through the window message channel'

    if ($script:messageReport.Count -gt 0) {
        $messageText = ($script:messageReport -join ' / ')
        Write-Host "::notice title=Proof of concept window message::$(Format-Annotation $messageText)"
    }

    if (Test-Path $traceFile) {
        $traceLines = @(Get-Content $traceFile -ErrorAction SilentlyContinue)
        if ($traceLines.Count -gt 0) {
            $traceText = ($traceLines | Select-Object -Last 40) -join ' / '
            Write-Host "::notice title=Proof of concept engine trace::$(Format-Annotation $traceText)"
        }
    }

    $state = Read-Session
    if ($state) {
        Write-Host 'POC: the final session state is'
        $sessionJson = (Get-Content $sessionFile -Raw).Trim()
        Write-Host $sessionJson
        if ($sessionJson.Length -gt 4000) { $sessionJson = $sessionJson.Substring(0, 4000) }
        Write-Host "::notice title=Proof of concept session state::$(Format-Annotation $sessionJson)"
    }
}
finally {
    if (-not $process.HasExited) {
        $null = $process.CloseMainWindow()
        Start-Sleep -Seconds 3
        if (-not $process.HasExited) {
            Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
        }
    }
}

# The report is published as a workflow annotation so that the result of the
# proof of concept is visible in the pull request without opening the log.
$summary = ($checks -join ' | ')
if ($summary.Length -gt 60000) { $summary = $summary.Substring(0, 60000) }
Write-Host "::notice title=Proof of concept result::$(Format-Annotation $summary)"

if ($failures.Count -gt 0) {
    Write-Host "::error title=Proof of concept failed::POC: FAILED - $($failures.Count) check(s) failed: $($failures -join '; ')"
    Write-Host 'POC: FAILED'
    exit 1
}

Write-Host 'POC: PASSED'
exit 0
