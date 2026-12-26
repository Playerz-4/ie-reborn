# Phase 7.5.3I.9.4.2 — X1 Final Acceptance Report

## Status
**RUNTIME EXECUTED (authorized). Outcome B — Core COM integration proven, secondary validation incomplete.**

Authorization: separate user message `YES_AUTHORIZE_PHASE753I942_X1_FINAL_ACCEPTANCE_DISPOSABLE`.
Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51952900712 (windows-2022, success). Ref `phase75-ie-integration` @ `4e58349`.

## 1. Executive summary
- Corrected build (includes timer fix + BeforeNavigate2 arg-parse fix: URL=`rgvarg[5]`, Flags=`rgvarg[4]`) ran on disposable windows-2022.
- **Core external COM integration PASS (x64 and x86 agent builds):** agent stayed alive with no IE, discovered genuine IE (agent-before-IE and IE-before-agent), acquired `IWebBrowser2`, found DWebBrowserEvents2 connection point, `Advise` succeeded, received real BeforeNavigate2 with correct URLs, NavigateComplete2 and DocumentComplete.
- **Lifecycle/multi-window (x64) PASS in exercised cases:** second window discovered/attached, second-window nav captured, OnQuit observed, remaining window nav after close captured, HWND-gone detach observed, IE restart rediscovered/reattached and nav captured.
- **Standard-user verification NOT AVAILABLE/NOT PROVEN:** runner `runnervm4wwbs\runneradmin`, admin=True, High Mandatory Level. No account/policy changes made.
- No registry writes, no security setting changes, no injection/hooks.

## 2. Authorization record
- Exact string: `YES_AUTHORIZE_PHASE753I942_X1_FINAL_ACCEPTANCE_DISPOSABLE` (separate user message).

## 3. Tested source commit
- `phase75-ie-integration` `4e58349` (workflow source checkout ref).

## 4. x86 build and hash
- `RebornIeIntegrationAgent.exe` (x86) SHA256 `23A963AEEA3F11C927D92960D4F8952AC7F0C627BA00ADAB75BC969BEC8F0B52` (73728 bytes). PASS.

## 5. x64 build and hash
- `RebornIeIntegrationAgent.exe` (x64) SHA256 `649293CDDDD7026C0304B867FAD0FAE132EEC3F8335B05F74DCA23F0E810F175` (87552 bytes). PASS.

## 6. Agent-before-IE results (PASS)
- x64 Case A: agent pid 5992 started, `alive_before_ie=True`, scans 1-10 count=0, IE started pid 2532, scan 11 discovered IE HWND 131594 PID 2532 `C:\Program Files\Internet Explorer\iexplore.exe`.
- x86 Case A: agent pid 8088 (arch=x86) alive before IE, discovered IE HWND 524666 PID 3224, attached.

## 7. IE-before-agent results (PASS)
- x64 Case B: IE pid 7592 started first; agent pid 6152 first scan count=2, discovered existing IE HWND 459130 PID 7592, attached, received nav.
- x86 Case B: IE pid 6764 started first; agent pid 6376 first scan count=2, discovered existing IE HWND 394112 PID 6764, attached, received nav.

## 8. IShellWindows discovery (PASS)
- Enumerated via IShellWindows; ShellWindows comparisons captured (`x64_case_a_shellwindows.txt` etc.). Agent logs show counts and candidates.

## 9. IWebBrowser2 acquisition (PASS)
- Confirmed by successful Advise path after QI (BROWSER_INTERFACE_ACQUIRED/attach path) and event delivery.

## 10. DWebBrowserEvents2 subscription (PASS)
- `EVENT_ADVISE_SUCCESS` observed: x64 Case A cookie 4 (and 4 for second/restart objects), x64 Case B cookie 4, x86 Case A cookie 4, x86 Case B cookie 4.

## 11. Corrected BeforeNavigate2 parsing (PASS)
- x64 Case A: `BeforeNavigate2 url="about:blank"`, `url="http://127.0.0.1:31337/"`, `url="https://example.com/"`, second window `url="http://127.0.0.1:31337/?second=1"`, after close `...?after_close=1`, after restart `...?restart=1`.
- x64 Case B: `url="http://127.0.0.1:31337/?case=b"`.
- x86 Case A: `url="http://127.0.0.1:31337/?x86=1"`, `url="https://example.com/"`.
- x86 Case B: `url="http://127.0.0.1:31337/?x86b=1"`.

## 12. NavigateComplete2 (PASS)
- x64 Case A: `about:blank`, `https://example.com/`.
- x86 Case A: `https://example.com/`.

## 13. DocumentComplete (PASS)
- x64 Case A: `about:blank`, `https://example.com/`.
- x86 Case A: `https://example.com/`.

## 14. x86 runtime results (PASS for exercised cases)
- x86 agent (arch=x86) attached to genuine x64 IE process, received correct BeforeNavigate2/NavigateComplete2/DocumentComplete, both Case A and Case B.

## 15. x64 runtime results (PASS)
- x64 agent attached, events correct, Case A and Case B.

## 16. Multiple-window results (PASS - exercised)
- Second IE window discovered as separate object (HWND 131780) and attached. Second-window BeforeNavigate2 captured. First window OnQuit observed (seq 9). Remaining window still received nav after close (seq 10). Both disconnected on full close.

## 17. Lifecycle results (PASS - exercised)
- Agent alive before IE; attach after launch; OnQuit observed; hwnd_gone disconnects; IE restart rediscovered/reattached (new PID 7992/HWND 131988) and event captured. Agent remained alive across restart.

## 18. Standard-user verification (NOT PROVEN)
- `identity=runnervm4wwbs\runneradmin`, `admin=True`, High Mandatory Level (whoami groups). `STANDARD_USER_VERIFICATION_NOT_AVAILABLE: runner is admin/High; no account changes allowed`.
- Genuine standard-user operation not proven. No account/policy changes were made.

## 19. EPM/security observations
- Read-only IE/zone settings captured (`ie_security_settings_readonly.json`). No security settings changed. No COM access failure observed.

## 20. Remaining limitations
- Standard-user/admin-free runtime proof missing (environment limitation; no policy/account changes allowed).
- Lifecycle matrix not exhaustive (no unexpected-crash injection; no agent-shutdown-while-IE-open dedicated case in this run; no long-run stress).
- Some navigations may produce no NavigateComplete2/DocumentComplete in logs where IE didn't complete in window (loopback not served as full page content beyond response) — but BeforeNavigate2 proved.
- Not connected to IPC/Navigation Router/CEF (by design).

## 21. Final acceptance classification
**Outcome B — Core COM integration proven, secondary validation incomplete.**

Core criteria PASS: agent alive without IE, agent-before-IE, IE-before-agent, genuine IE identification, IWebBrowser2, FindConnectionPoint, Advise, correct BeforeNavigate2 URL, NavigateComplete2, DocumentComplete, x64 runtime, x86 runtime, multiple windows (exercised), IE restart recovery/lifecycle (exercised), Windows security unchanged.
Not PASS: genuine standard-user operation (not available/proven).

Do not claim Outcome A.
