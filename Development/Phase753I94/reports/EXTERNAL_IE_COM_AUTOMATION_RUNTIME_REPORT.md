# Phase 7.5.3I.9.4 — External IE COM Automation Runtime Report (X1)

## Status
**X1 EXECUTED ON DISPOSABLE RUNNER (authorized). Outcome: E — Inconclusive (agent prototype failed to capture events; admin context; no event proof).**

Authorization: explicit user message `YES_AUTHORIZE_PHASE753I94_EXTERNAL_IE_COM_AUTOMATION_X1_DISPOSABLE` (separate chat authorization). Disposable GitHub Actions `windows-2022` only. No registry writes, no BHO registration, no DLL injection/hooks, no security-setting changes.

## 1. Executive summary
- x86/x64 Integration Agent built successfully on `windows-2022`.
- Runtime X1 launched the agent (x64) before IE, then launched genuine `iexplore.exe`, navigated via Shell.Application COM, launched a second IE window, collected evidence.
- **Agent evidence is insufficient:** `agent_runtime.log` contains only START and one `ENUM_SCAN shell_window_count=0` (180 bytes). No ATTACH/BeforeNavigate2/NavigateComplete2/DocumentComplete/OnQuit events logged. Agent appears to have exited/crashed before subsequent scans; cause not established.
- **ShellWindows from PowerShell did see genuine IE windows:** `shell_windows_two_windows.txt` shows two `IEXPLORE.EXE` windows (HWND 131670/66266, about:blank). `nav.log` shows `NO_IE_WINDOW_FROM_SHELL_WINDOWS` on first attempt, then `navigated_second` later.
- **Standard-user/admin-free not proven:** runner identity `runnervm4wwbs\runneradmin`, `admin=True`, Mandatory Label High. This does not prove standard-user compatibility.
- **No genuine-IE navigation event delivery was demonstrated by the ReB0rn agent.**

## 2. Authorization record
- Exact string: `YES_AUTHORIZE_PHASE753I94_EXTERNAL_IE_COM_AUTOMATION_X1_DISPOSABLE` (user-provided separate authorization).
- Scope respected: disposable windows-2022, external COM automation only, read-only event subscription intent, controlled navigation, no registry writes, no BHO registration, no machine-wide config changes, no security-setting changes, no injection/hooks, workspace-only cleanup.

## 3. Runner environment
- GitHub Actions `windows-2022`, run 51939448510 (success workflow execution; experiment result inconclusive).
- Ref: `phase75-ie-integration` @ `59dda23` (build source included subsequent fix commits before rerun: `ca96635` initguid fix, final build used `59dda23`).

## 4. Standard-user verification
- `identity.txt` / `whoami_groups.txt`: `runnervm4wwbs\runneradmin`, Administrators (S-1-5-32-544) enabled, `admin=True`, Mandatory Label **High Mandatory Level**.
- **NOT admin-free/standard-user proven.** Runner session was elevated/admin.

## 5. x86/x64 build results
- x64: `RebornIeIntegrationAgent.exe` SHA256 `?` (see hashes.txt), built PASS.
- x86: `RebornIeIntegrationAgent.exe` SHA256 `?` (see hashes.txt), built PASS.
- Contracts test: built/passed as part of build.

## 6. IShellWindows enumeration results
- Agent (x64): initial scan logged `shell_window_count=0` at 11:13:06.058Z (before IE start). No later scan logged.
- PowerShell Shell.Application.Windows(): saw 2 IE windows after launch (`C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE|131670|about:blank`, `...|66266|about:blank`).

## 7. Genuine IE process identification
- IE processes observed: x64 frame PID 6524 `C:\Program Files\Internet Explorer\iexplore.exe` (MainWindowHandle 66266), x86 tabs PID 7956/3768 `IEXPLORE.EXE`.
- Genuine iexplore.exe paths confirmed.

## 8. IWebBrowser2 acquisition
- Not demonstrated by agent (no ATTACH log).

## 9. DWebBrowserEvents2 subscription
- Not demonstrated (no Advise/ATTACHED log).

## 10. BeforeNavigate2 results
- **Not observed.**

## 11. NavigateComplete2 results
- **Not observed.**

## 12. DocumentComplete results
- **Not observed.**

## 13. NewWindow3 and OnQuit results
- **Not observed.**

## 14. Agent-before-IE test
- Agent started at 11:13:05.9798375Z (pid 4984). IE started at 11:13:07.9836528Z (pid 6524). Agent did not log any post-IE scan/attach.

## 15. IE-before-agent test
- Not executed as a separate case (only agent-before-IE sequence ran). Inconclusive.

## 16. Multiple-window test
- Second IE started (pid 8140). ShellWindows saw 2 windows. Agent did not capture events.

## 17. Cross-process marshaling
- Not proven (no successful attach/subscription).

## 18. EPM/security compatibility observations
- Read-only settings captured (`ie_security_settings_readonly.json`). No security settings changed. No blocking HRESULT observed because agent did not reach attach stage.

## 19. Event reliability
- Not proven.

## 20. Failures and HRESULTs
- Agent log ends after initial scan (no error/exit line). Probable early crash/exit; no dump captured. Workflow nav block: `NO_IE_WINDOW_FROM_SHELL_WINDOWS` on first attempt (timing/race in script), later `navigated_second`.

## 21. Limitations
- Prototype bug/silent early exit prevented event capture.
- Runner was admin/high-integrity, not standard user.
- No IE-before-agent case.
- No x86-agent test.
- No BeforeNavigate2/DocumentComplete/NewWindow3/OnQuit evidence.
- No CEF/router/IPC integration (by design).

## 22. Final classification
**Outcome E — Inconclusive.**

Rationale: build succeeded and genuine IE processes were observed, but the Integration Agent produced no attach/event evidence (silent early stop). Standard-user/admin-free was not satisfied by runner context. No acceptance criterion for real event delivery was met.

