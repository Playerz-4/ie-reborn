# Phase 7.5.3I.9.4.1 — X1 Agent Reliability Fix Report

## Status
**Stage 1 complete. Stage 3 authorized rerun EXECUTED (disposable windows-2022). Outcome: C — Partial event capture (core integration proven; acceptance gaps remain).**

Authorization: exact separate user message `YES_AUTHORIZE_PHASE753I941_X1_DEBUG_RERUN_DISPOSABLE`.

## 1. Executive summary
- Fixed the I.9.4 X1 defect (timer-ID mismatch) that prevented periodic scans. Added structured logging/heartbeat/shutdown.
- Authorized rerun (run 51947392482, windows-2022, ref `phase75-ie-integration`) proved the core external COM automation path works on genuine IE:
  - agent stayed alive with zero IE windows (Case A)
  - discovered genuine `iexplore.exe` after launch
  - obtained `IWebBrowser2`, found connection point, `Advise` succeeded
  - received real `BeforeNavigate2` (and `NavigateComplete2`/`DocumentComplete` for example.com) from genuine IE
  - Case B (IE before agent) also attached and received real `BeforeNavigate2`
- Remaining gaps: BeforeNavigate2 URL field was misparsed in this build (logged nav flag `256` instead of URL; parsing fix committed after rerun), standard-user/admin-free not proven (runner admin/High), x86 agent runtime not tested, multi-window nav coverage incomplete.

## 2. Previous X1 failure analysis (run 51939448510)
- Agent log: only START + one `ENUM_SCAN shell_window_count=0`; no later scans/attach/events/exit.
- Genuine IE was present (ShellWindows saw 2 IE windows). Runner admin/High.

## 3. Exact cause
**Timer ID mismatch** in `Development/Phase753I94/src/IntegrationAgent/main.cpp`.
- Before: `SetTimer(nullptr, 1, 1000, nullptr)` then `if (msg.message == WM_TIMER && msg.wParam == 1) ...`
- With `hwnd==NULL`, Windows returns/dispatches an actual timer ID (not 1). Handler never matched; periodic scans never ran; agent stayed alive inert.
- Confirmed by fix: rerun shows scans every 1s and heartbeat.

## 4. Code changes
- `Development/Phase753I94/src/IntegrationAgent/main.cpp`: timer dispatch fixed (`msg.wParam == timer`), structured ms/PID/TID/arch logging, milestones, heartbeat, scan/attach/event counters, HRESULT logging, dead-HWND cleanup, graceful unadvise/release/shutdown, duration exit.
- Post-rerun parsing fix committed: BeforeNavigate2 uses 7-arg reverse layout (`URL=rgvarg[5], TargetFrameName=rgvarg[3], Flags=rgvarg[4]`); previous build incorrectly read `rgvarg[4]` as URL and logged nav flag (256).

## 5-9. COM/enum/attach/lifetime/logging
- Single STA CoInitializeEx checked; CoUninitialize on exit.
- Per-scan ShellWindows create/count/item/QI logging with HRESULTs; empty scans normal.
- Duplicate attach prevented by object key; dead HWND detached.
- Connection point found + Advise logged with cookie; unadvise on shutdown.

## 10. Workflow
- `.github/workflows/test-phase753i941-x1-debug-rerun.yml` (gated by exact auth). Captures identity/groups, loopback, Case A/B, alive-before-IE, ShellWindows comparison, process maps, agent exit codes, logs.

## 11. x86 build
- PASS (rerun). SHA256 `F80F34FA2A4233467F27040D5C920CE8E145CC302A7F415109FA9C48A6FA8BF8` (73728 bytes). Runtime not tested.

## 12. x64 build
- PASS (rerun). SHA256 `6CECEE6B70A1A92E74F19810B4EE7301FF0136122C334247A0CF8F994CCB0FFE` (87552 bytes). Runtime tested.

## 13. Automated test results
- `Development/Phase753I941/scripts/Stage1Validation.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS

## 14. Runtime rerun results (authorized)
Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51947392482

### Case A (agent before IE)
- Agent started pid=7608, alive before IE (`agent_case_a_alive_before_ie=True`).
- Initial scans 1-4: `SHELLWINDOWS_COUNT count=0` (normal).
- IE started pid=8112 (`C:\Program Files\Internet Explorer\iexplore.exe`).
- Scan 10: count=1, IE discovered `hwnd=393348 pid=8112 arch=x64 exe="C:\Program Files\Internet Explorer\iexplore.exe"`.
- `EVENT_ADVISE_SUCCESS cookie=4`.
- Events received (real DWebBrowserEvents2):
  - seq=1 BeforeNavigate2 (URL misparsed as `256` by build bug; event delivered)
  - seq=2 BeforeNavigate2 (misparsed as `256`; timing immediately precedes example.com NavigateComplete2)
  - seq=3 NavigateComplete2 url="https://example.com/"
  - seq=4 DocumentComplete url="https://example.com/"
  - seq=5 BeforeNavigate2 from second IE window (pid 7572) after attach (Advise success cookie=4)

### Case B (IE before agent)
- IE started first (pid 7572). Agent started later pid=8016.
- First scan: `count=2`, discovered `hwnd=394010 pid=7572 arch=x64 exe="C:\Program Files\Internet Explorer\iexplore.exe"`, `EVENT_ADVISE_SUCCESS cookie=5`.
- seq=1 BeforeNavigate2 received (URL misparsed as `256` by build bug; event delivered).

### Process/identity
- Runner identity: `runnervm4wwbs\runneradmin`, `admin=True`, Mandatory Label High (standard-user NOT proven).

## 15. Remaining uncertainties / gaps
- BeforeNavigate2 URL parsing bug in executed build (fixed in source after rerun; needs rerun to confirm URL text).
- Standard-user/admin-free not proven (disallowed to change account permissions).
- x86 agent runtime not tested.
- Multiple-window nav event coverage limited (second window attached + BeforeNavigate2 seen; not full matrix).
- No OnQuit/close/restart full lifecycle evidence in this simplified rerun.
- No IPC/CEF integration (by design).

## 16. Result classification
**Outcome C — Partial event capture.**

Proven: agent alive, genuine IE discovered, IWebBrowser2 obtained, Advise succeeded, real BeforeNavigate2/NavigateComplete2/DocumentComplete delivered, both startup orders work. Not Outcome A due to standard-user not proven, x86 runtime not proven, BeforeNavigate2 URL logging bug in executed build, incomplete lifecycle/multi-window matrix.
