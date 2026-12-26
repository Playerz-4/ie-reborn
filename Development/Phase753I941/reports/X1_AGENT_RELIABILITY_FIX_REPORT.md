# Phase 7.5.3I.9.4.1 — X1 Agent Reliability Fix Report (Stage 1)

## Status
**STAGE 1 COMPLETE. Runtime X1 debug rerun NOT EXECUTED (no explicit authorization received).**

Required separate authorization (`YES_AUTHORIZE_PHASE753I941_X1_DEBUG_RERUN_DISPOSABLE`) not received. The string in the prompt does not count. No workflow dispatched. No runtime test run.

## 1. Executive summary
- Investigated failed X1 run 51939448510 (Outcome E). Root defect identified in `Development/Phase753I94/src/IntegrationAgent/main.cpp`: **timer ID mismatch**.
- The agent created a thread timer with `SetTimer(nullptr, 1, 1000, nullptr)` and then checked `msg.wParam == 1`. For `SetTimer` with `hwnd==NULL`, Windows ignores the supplied `nIDEvent` and returns/dispatches an actual timer ID; therefore the WM_TIMER handler never matched, `ScanShellWindows()` never ran again, and no post-initial scan/attach/event logs were produced. The agent stayed alive until the workflow killed it. This exactly matches evidence (START + one ENUM_SCAN count=0 only).
- Fixed the agent: compare `msg.wParam == timer`; added heartbeat/structured logging/explicit milestones/shutdown logging; improved scan/attach diagnostics.
- Prepared new gated workflow template for I.9.4.1 debug rerun (exact auth gate). Not dispatched.

## 2. Previous X1 failure analysis (run 51939448510)
- Build: PASS x64/x86.
- Genuine IE observed (frame PID 6524, tab PIDs 7956/3768, second window 8140). ShellWindows (PowerShell) saw 2 IE windows.
- Agent log: only `START agent_arch=x64 CoInitializeEx=0x00000000 ...` and `ENUM_SCAN shell_window_count=0` (180 bytes). No second scan, no ATTACH, no Advise, no events, no EXIT.
- Workflow killed agent at end (`Stop-Process`), so missing EXIT is consistent with external kill; missing second scan is not.
- Runner was admin/High Mandatory Level (standard-user not proven).

## 3. Exact cause of missing logs / early termination
**Primary defect:** timer dispatch condition used hardcoded `1` instead of the returned timer ID.
- Code before fix: `UINT_PTR timer = SetTimer(nullptr, 1, 1000, nullptr); ... if (msg.message == WM_TIMER && msg.wParam == 1) { ScanShellWindows(); ... }`
- Effect: WM_TIMER messages were received by the message loop but ignored by the handler; periodic scans never executed; agent remained alive but inert. This explains: no `ENUM_SCAN_BEGIN/COMPLETE` after first scan, no heartbeat, no duration-elapsed shutdown, no attach/event logs.
- Not evidence of IShellWindows incompatibility; not evidence of COM init failure.

## 4. Code changes
- `Development/Phase753I94/src/IntegrationAgent/main.cpp`
  - Fixed timer check: `msg.wParam == timer` and `msg.hwnd == nullptr`.
  - Added structured log fields: timestamp(ms), pid, tid, arch, component, operation.
  - Added milestones: `AGENT_START`, `PROCESS_IDENTITY`, `COM_INITIALIZE_BEGIN/SUCCESS/FAILED`, `MESSAGE_LOOP_START`, `TIMER_CREATED/TIMER_CREATE_FAILED`, `ENUM_SCAN_BEGIN/COMPLETE`, `SHELLWINDOWS_CREATE_SUCCESS/FAILED`, `SHELLWINDOWS_COUNT`, `ENUM_ITEM_FAILED`, `QUERY_IWEBBROWSER_FAILED`, `IE_WINDOW_CANDIDATE`, `BROWSER_INTERFACE_ACQUIRED`, `CONNECTION_POINT_FOUND`, `EVENT_ADVISE_BEGIN/SUCCESS/FAILED`, `FIND_CONNECTION_POINT_FAILED`, `GET_HWND_FAILED`, `EVENT_RECEIVED`, `EVENT_UNADVISE`, `BROWSER_DISCONNECTED`, `HEARTBEAT`, `AGENT_SHUTDOWN`, `AGENT_EXIT`.
  - Added 5s heartbeat and scan/attach/event counters.
  - Added explicit duration-elapsed shutdown path.
  - Added cleanup/unadvise/release on shutdown and log flush.
  - Kept observation-only behavior (no cancel/redirect/injection/registry writes).

## 5. COM lifecycle corrections
- Single STA init (`CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)`) checked; failure logged and exits with code 2.
- Matching `CoUninitialize()` on normal exit.
- Interfaces released; connection points unadvised on detach/shutdown.

## 6. Enumeration corrections
- Per-scan begin/complete logging with scan number.
- Logs ShellWindows create/count/item/query failures with HRESULT.
- Continues scanning on empty count (normal).
- Cleans dead HWND attachments.

## 7. Event subscription corrections
- Logs QI/FindConnectionPoint/Advise stages and HRESULTs.
- Tracks cookie and avoids duplicate attach by object key.
- OnQuit observed/logged.

## 8. Agent lifetime improvements
- Agent remains alive when no IE exists (initial scan zero is normal).
- Periodic scan via WM_TIMER (default 1000ms, configurable `--scan-ms`).
- Graceful duration shutdown (`--duration-ms`) and final cleanup.

## 9. Logging improvements
- Immediate flush per line; mutex-protected file+stdout.
- Millisecond timestamps, PID/TID/arch.

## 10. Workflow process-management improvements
- New template: `Development/Phase753I941/workflows/phase753i941-x1-debug-rerun.yml`.
- Captures agent PID/start/exit code, alive-before-IE check, case A (agent before IE) and case B (IE before agent), ShellWindows comparison, loopback-served evidence, process map, logs copied after controlled stop.
- Runtime gated by exact auth `YES_AUTHORIZE_PHASE753I941_X1_DEBUG_RERUN_DISPOSABLE`. No schedule/push trigger.

## 11. x86 build results
- Not rebuilt locally. Previous X1 build PASS (SHA256 `66479D2028DB8D843CE086A1309D77214529558A6CACD908CDABA5BC98ABD95B`). Source changed after that build; rerun must rebuild.

## 12. x64 build results
- Not rebuilt locally. Previous X1 build PASS (SHA256 `2DC55B80CC5B0A2E950C0C255157631BBB1A5329B68F972C185820991ED439D4`). Source changed after that build; rerun must rebuild.

## 13. Automated test results
- `Development/Phase753I941/scripts/Stage1Validation.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS
- Existing `Development/Phase753I94/tests/contracts_tests.cpp` still present (Windows build in CI).

## 14. Runtime experiment plan (NOT EXECUTED — AWAITING SEPARATE EXPLICIT AUTHORIZATION)
- Authorization required: exact separate message `YES_AUTHORIZE_PHASE753I941_X1_DEBUG_RERUN_DISPOSABLE`.
- Disposable `windows-2022` only. No registry writes, no BHO registration, no injection/hooks, no security/account-policy changes.
- Build x86/x64 from fixed commit; record hashes.
- Case A: start agent, confirm heartbeat/alive with zero IE windows, start genuine IE, confirm discovery/attach/Advise/BeforeNavigate2, navigate controlled URLs, second window, close/restart.
- Case B: start genuine IE first, then start agent, confirm attach to existing IE and event capture.
- Capture agent logs, exit codes, ShellWindows comparison, IE process map, loopback-served evidence, read-only EPM/Protected Mode settings, identity/elevation.
- Standard-user: mark NOT PROVEN if runner cannot provide genuine standard-user session (no account-permission changes allowed).

## 15. Remaining uncertainties
- Agent fix compiles on VS2022 (expected) but not locally built here.
- Real IE DWebBrowserEvents2 attach/event delivery still unproven.
- Standard-user/admin-free cannot be proven on normal GH Actions admin runner without policy/account changes (disallowed).
- EPM/Protected Mode COM access remains unproven.
- NewWindow3 DISPPARAMS layout may vary; logged conservatively.
