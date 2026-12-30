# Phase 7.5.3I.9.6 - Navigation Router -> CEF 156 Host Integration (Hardened)

## Status
**PARTIAL (code hardened + regression/CI smoke coverage prepared; no new authorized genuine-IE/CEF runtime experiment dispatched).**

## 1. Existing CEF architecture discovered
- **CEF 156 host/runtime:** `Development/Phase75C` (`RebornCefHostRuntime`, `RebornNavigationBridge`, `StandaloneBrowserWindow`, `Phase75CHostMain`).
- **CEF engine layer:** `Development/Phase73E` (`CefRuntime`/`CefLifecycleManager`, `CefBrowserManager`, `CefBrowserClient`, `CefBrowserInstance`, `BrowserNavigationController`, `BrowserHostWindow/Layout`).
- **CEF version gate:** Phase75C CMake requires exact CEF 156.0.35 + Chromium 156.0.8078.149 (`cef_version.h` check; sandbox ON; bootstrap.exe; no `--no-sandbox`).
- **IPC/router:** Phase75 `IpcServer/Auth/Crypto/Identity/Protocol/Bootstrap`, `NavigationRouter`.
- **Flow:** authenticated IPC -> `IpcServer` handler -> `RebornCefHostRuntime` -> `RebornNavigationBridge` -> `BrowserNavigationController` -> CEF `LoadURL`. UI/message loop pumps `CefDoMessageLoopWork()`.

## 2. Hardening implemented (this pass)
### A) Explicit ticket provenance/ownership (no router-existence heuristic)
- Added `TicketProvenanceMode` (`ExternalAgentCorrelation` default, `InternalBho` supported).
- **External-agent mode:** client `ticket_id` is correlation only; runtime never uses `router_->Get(msg.ticket_id)` existence as provenance. Host creates host-owned router ticket and preserves client correlation id in ack.
- **Internal/BHO mode:** existing router ticket is accepted only with authenticated session ownership/binding (session owns browser and ticket is unbound-or-owned-by-same-session). Router existence alone is not sufficient; cross-session hijack is rejected.
- Provenance/ownership uses authenticated IPC session id (server-issued) and recorded session identity (`ProcessIdentity` captured on authenticated session open/message).

### B) Async CEF browser creation readiness
- New external-browser mappings may require async CEF browser creation. If CEF browser is not ready, runtime queues a bounded pending navigation (`PendingNavigation`) and returns accepted.
- Pending navigations are drained on the CEF UI thread (`PumpUiThreadWork()` / `RunMessageLoopFor()`), only after browser object is ready. Creation/error states fail pending tickets explicitly.
- Bounded queue: per-browser and total limits (`max_pending_navigations_per_browser`, `max_pending_navigations_total`).

### C) CEF thread affinity/dispatch
- No IPC-thread CEF calls for navigation handling. `HandleNavigationRequest` performs validation + atomic reservation on IPC thread, then dispatches execution to CEF UI thread via `CefPostTask(TID_UI, ...)` with bounded synchronous wait.
- UI-thread work includes browser mapping/creation, router ticket creation/execution, and pending-nav drain trigger.
- `RunWinMain` host loop now calls `runtime.PumpUiThreadWork()` after `CefDoMessageLoopWork()`.

### D) Atomic duplicate reservation + session-aware mapping cleanup
- Duplicate reservation is atomic across concurrent IPC threads via `reserved_client_requests_` checked/inserted before dispatch; committed to `seen_client_requests_` only on accepted commit; removed on failure/timeout.
- Mappings are session-owned (`BrowserMapping.session_id`) and cannot be reused by another session.
- Session close cleanup removes browser ownership, ticket ownership, seen/reserved correlation keys for session, session-owned mappings, and session-owned pending navigations.

### E) Completion/failure ownership
- `NavigationCompleted/Failed` messages are applied only for tickets owned by the authenticated session; unowned completion/failure is ignored (no mutation).

## 3. Source changes
- `Development/Phase75C/src/runtime/RebornCefHostRuntime.h`
- `Development/Phase75C/src/runtime/RebornCefHostRuntime.cpp`
- `Development/Phase75C/src/host/Phase75CHostMain.cpp`
- `Development/Phase75C/tests/ipc_host_smoke_tests.cpp` (added `--runtime-regression` real-CEF regression mode)
- `.github/workflows/build-phase75c-cef-host.yml` (runtime regression step; smoke step no longer `continue-on-error`; artifacts/log/outcome/manifest always uploaded)

## 4. CEF 156 version verification
- Enforced by `Development/Phase75C/CMakeLists.txt` at configure time (exact 156.0.35 / 8078.149). CI workflow downloads pinned SHA256-verified CEF standard distribution for x86/x64. Sandbox ON/bootstrap.exe preserved; no `--no-sandbox`.

## 5. Automated-test / CI results
- Local: no local MSVC+CEF compile executed in this environment (no compiler/CEF toolchain). Static inspection only.
- Existing Phase75C unit test target: `Phase75CNavigationBridgeTests` unchanged.
- New real-CEF runtime regression mode: `Phase75CIpcHostSmokeTests.exe --runtime-regression` (sandbox ON, bootstrap.exe) covers external provenance/collision, internal compatibility, UI-thread dispatch, concurrent duplicate reservation, mapping isolation, session close cleanup, async-create mapping path, invalid-URL failure.
- Existing real-CEF smoke mode retained: `--ipc-host-smoke`.
- CI workflow updated to run both modes and fail job on nonzero exit; logs/outcomes/manifests uploaded via `build/*.log` and `build/*.txt` and explicit exe/dll artifact paths.
- **CI execution status for this hardening commit:** not executed in this session (must be read from GitHub Actions run after push).

## 6. Actual runtime navigation evidence
- Previous controlled smoke evidence exists from earlier Phase75C runs (not re-run in this session). This hardening pass adds runtime-regression coverage but no new CI/GitHub Actions evidence was captured before this report edit.

## 7. Genuine-IE / CEF runtime verification (Level 2) status
- **NOT RUN / NOT PROVEN.** No genuine-IE/CEF runtime experiment dispatched in this session.
- Required before dispatch: fresh explicit user authorization for a genuine `iexplore.exe` runtime experiment that may launch controlled IE and the Phase75C CEF host/runtime on this machine (or an explicitly authorized runner), with documented process, no security-setting changes, no sandbox disable, and no registry writes. Do not reuse I.9.5 authorization.
- Level 2 evidence still required from authorized run: genuine IE navigation observed by external agent -> authenticated IPC accepted by CEF host -> router-owned ticket created/accepted -> CEF browser navigation dispatch/lifecycle observed (load/start/end/error callbacks/log correlation) for the same correlation.

## 8. Whether rendering inside genuine IE was achieved (Level 3)
- **No. Level 3 not achieved / not tested.** No CEF content is proven rendered inside genuine IE content area. Do not claim.

## 9. Standard-user verification status
- NOT PROVEN (GH Actions runners are admin/high-integrity; no standard-user runtime evidence).

## 10. Final outcome classification
**PARTIAL.** The 4 requested hardening areas are implemented in code and covered by added real-CEF regression/CI smoke wiring, but no new CI runtime evidence or authorized genuine-IE CEF runtime evidence was captured in this session.

## 11. Remaining blockers / next phase
- Run/inspect CI x86+x64 for the hardening commit: confirm configure/build/bridge tests/runtime regression/smoke exit codes and artifact manifests/logs present.
- Obtain fresh explicit authorization for genuine-IE -> CEF host runtime verification (Level 2 only).
- After Level 2 is proven, design separate Level 3 experiment (CEF content inside genuine IE content area) with explicit authorization and evidence criteria.

## 12. Compile-fix rerun (post-6b962a9)

### Original compiler failure (CI run 51984476865)
- Workflow: `Build Phase 7.5.3C CEF Host Runtime` (x86+x64)
- CEF download/SHA256/configure: PASS (both arches)
- Phase75CHost build: PASS
- Phase75CNavigationBridgeTests build: PASS
- Phase75CIpcHostSmokeTests build: **FAIL** (both arches)
- Error:
  - `Development/Phase75C/tests/ipc_host_smoke_tests.cpp(129,31): error C3861: 'CefDoMessageLoopWork': identifier not found`
  - `Development/Phase75C/tests/ipc_host_smoke_tests.cpp(215,35): error C3861: 'CefDoMessageLoopWork': identifier not found`
- Runtime regression and authenticated IPC smoke steps skipped because smoke-test target did not compile.
- Classification of that run: compile-time failure (not CEF runtime failure).

### Exact source correction
- File: `Development/Phase75C/tests/ipc_host_smoke_tests.cpp`
- Added missing CEF header: `#include "include/cef_app.h"` (declaration source for `CefDoMessageLoopWork()`, consistent with existing Phase73E/Phase75C usage).
- No test logic weakened; no message-loop pumping removed; no sandbox changes.

### Rerun evidence
- Pending (see commit/CI run recorded below).

### Rerun result (CI run 51985729107, commit 4c313c9)
- x86: configure PASS, build PASS, `Phase75CNavigationBridgeTests` PASS. Runtime regression step **FAIL (PRECHECK_MISSING_EXE)** because `Phase75CIpcHostSmokeTests.exe` not found. Smoke skipped.
- x64: configure PASS, build PASS, `Phase75CNavigationBridgeTests` PASS. Runtime regression step **FAIL (PRECHECK_MISSING_EXE)** because `Phase75CIpcHostSmokeTests.exe` not found. Smoke skipped.
- Artifacts showed `Phase75CHost.dll`, `Phase75CIpcHostSmokeTests.dll`, `Phase75CNavigationBridgeTests.exe` present; **missing bootstrap-copied `.exe`** for host/smoke on both arches.
- Root cause: CMake post-build bootstrap copy was guarded by `if(EXISTS "${CEF_BINARY_DIR}/bootstrap.exe")` at configure time; `CEF_BINARY_DIR` was not a literal existing path in this context, so the copy command was never added. (Same latent packaging issue existed before; prior workflow masked it with `continue-on-error`.)
- Correction: guard/copy from `${CEF_ROOT}/Release/bootstrap.exe` (validated CEF root layout) and fail configure if missing (`Development/Phase75C/CMakeLists.txt`).

### Rerun result (CI run 51986642927, commit f2a13d7)
- x86: configure PASS, build PASS (bootstrap exe now produced), bridge tests PASS. Runtime regression **FAIL (exit code 10)**: `init_ok=0 msg=ExecuteSubprocessIfNeeded must be called before Initialize`. Smoke skipped.
- x64: same failure.
- Root cause: smoke test called `ExecuteSubprocessIfNeeded()` on a throwaway `CefRuntime` instance but called `Initialize()` on `RebornCefHostRuntime`'s internal runtime (which had not been marked subprocess-checked). Same latent pattern existed in host main.
- Correction: added `RebornCefHostRuntime::ExecuteSubprocessIfNeeded()` delegating to internal runtime; smoke test and host main now call it on the actual runtime instance.

### Rerun result (CI run 51987510911, commit ad9d327)
- x86/x64: configure PASS, build PASS, bridge tests PASS, bootstrap exe present.
- Runtime regression: **FAIL (exit code -1073741819 / 0xC0000005 access violation)** on both arches during CEF startup (before test output). Logs show repeated `Network service crashed or was terminated, restarting service` and GPU cache file-lock errors; no `init_ok`/test PASS lines emitted.
- Smoke: skipped (regression step failed).
- Artifacts uploaded (logs/outcomes/manifests present).
- Classification impact: compile/packaging fixes verified; runtime regression/smoke not verified due CEF startup crash in CI (not a compile failure; not a proven regression of the I.9.6 routing/ownership logic).

## 2026-12-27 addendum: CEF 156 subprocess dispatch investigation (PARTIAL)

- Scope: controlled Phase75C bootstrap host only. No genuine IE-to-CEF runtime experiment dispatched.
- Evidence (run 51999280975, x86/x64): runtime regression reached CefInitialize_BEGIN/CefInitialize_DONE ok=1, IPC start, browser creation request, RUN_RUNTIME_REGRESSION_BEGIN, then repeated Network service crashed or was terminated, restarting service and AV 0xC0000005. Diag showed many RUNWINMAIN_START entries reaching only sandbox_info=present (no CONFIGURE_BEGIN/subprocess-check markers) and only browser-process CefExecuteProcess_DONE has_type_arg=0 markers in captured stdout; no has_type_arg=1 subprocess markers were captured in stdout/diag.
- Root-cause hypothesis supported by code+evidence: RunWinMain (host + smoke DLL) performed runtime/config/IPC crypto RNG setup before CefExecuteProcess. CEF bootstrap contract requires subprocess dispatch as early as possible (CefExecuteProcess first; see official cefsimple bootstrap pattern). Sandboxed CEF subprocesses entering DLL pre-dispatch work crashed before reaching CefExecuteProcess, causing subprocess crash/restart loops and eventual browser-process AV.
- Correction (minimal): added CefRuntime::EarlyExecuteSubprocessIfNeeded() static early dispatch with process-wide cached result; moved subprocess dispatch to the very first step in both bootstrap DLL RunWinMain entrypoints (before config/crypto/runtime construction). Kept fork-storm guard and diagnostics (diagnostics moved after CefExecuteProcess to avoid pre-dispatch work).
- Regression/CI changes: added --subprocess-dispatch-probe (browser-process early-dispatch path through real bootstrap exe), workflow subprocess-dispatch evidence check from diag, manifest/final-gate entries. Runtime regression/smoke still required to exit 0.
- Status: PARTIAL pending CI confirmation of run with this fix. Do not claim Level 2/Level 3/standard-user proof.

## 2026-12-27 addendum: c60c16a CI verification and failure isolation (PARTIAL)

- **Branch/HEAD verified:** `phase75-ie-integration`, HEAD `c60c16a43bfa4a2cf421bfc9ca515084fef6fdac` pushed; working tree had only untracked local artifact/build directories.
- **Commit history of I.9.6 recovery:** `6b962a9`, `4c313c9`, `f2a13d7`, `ad9d327`, `e8ab6a1`, `7750c3e`, `3db0701`, `7e07b19`, `c8b42fb`, `ee7840c`, `c60c16a`.
- **c60c16a CI run:** `52015170017` — https://github.com/Playerz-4/ie-reborn/actions/runs/52015170017 — conclusion **failure** (x86 and x64 jobs both failed final gate).
- **Compilation correction confirmed:** `TicketState` is `enum class TicketState { kCreated, kRouted, kCancelled, kCompleted, kFailed, kExpired }` (`Development/Phase75/src/router/NavigationTicket.h:7`). `CompleteAllRouterTickets()` in `Development/Phase75C/tests/ipc_host_smoke_tests.cpp` now completes `kCreated`/`kRouted` tickets (real active states) via `NavigationRouter::Complete()`; existing ownership/provenance/duplicate checks unchanged. Both x86 and x64 compiled successfully; configure, Release build, navigation bridge tests, and browser-process dispatch probe all passed (probe exit `0`; `SUBPROCESS_DISPATCH_EVIDENCE=PASS`).
- **Direct diagnostic evidence from 52015170017 (x86 and x64):**
  - Runtime regression: `RUNTIME_REGRESSION_FAILURES=3` (down from 6): `concurrent duplicate: exactly one accepted detail=accepted=0 rejected=2`, `concurrent duplicate: one rejected`, `UI-thread dispatch from worker thread accepted`. All other regression checks passed; `RUN_RUNTIME_REGRESSION_DONE rc=1` followed by `CRASH_EXCEPTION_CODE=0xC0000005` and `RUNTIME_REGRESSION_EXIT_CODE=-1073741819` on both arches.
  - Authenticated IPC smoke: `client_connected=1`, `session_id=<non-zero>`, `reg_sent=1 connected=1`, `nav_valid=1 nav_validate=`, `client_ok=0 err=no response (connected=0)`, `server_last_error=loop send response failed gle=0`, `router_tickets=0`; then `CRASH_EXCEPTION_CODE=0xC0000005` and `RUNTIME_SMOKE_EXIT_CODE=-1073741819`.
  - Browser-process dispatch: `CefExecuteProcess_DONE exit_code=-1 has_type_arg=0 type=(none)`, `CefInitialize_DONE ok=1`, `ipc_ok=1`, browser creation requested. `observed_type_arg_subprocess_marker=False` (child CEF subprocess not yet independently proven).
  - Artifact manifests present on both arches (configure/build/bridge/probe/regression/smoke logs, outcomes, diag, CEF log, exes/dlls); `CRASH_DUMPS` not generated yet.
- **Diagnosis (code + log evidence, confirmed where noted):**
  1. **Concurrent-duplicate test defect (confirmed from code):** the test used session `200` against `browser_id=1` owned by session `100`; `EnsureBrowserMappingOnUiThread()` correctly rejected the unowned session, so *both* attempts were rejected by ownership rather than duplicate reservation. Fix: use the owning session `100` so atomic duplicate reservation is exercised.
  2. **UI-thread dispatch rejection (confirmed from code):** internal/BHO checks left active router tickets for the browser; `NavigationRouter::HandleBeforeNavigate2()` returns `existing active ticket` while an active ticket exists. Fix: complete active router tickets between regression sections (simulating CEF navigation completion; production active-ticket rules unchanged).
  3. **Authenticated IPC smoke failure (confirmed from deadlock analysis):** smoke blocked the CEF UI thread (main thread) inside `client.WaitForResponse()` while `RebornCefHostRuntime::OnMessage()` -> `RunOnUiThreadSync()` waited for a `CefPostTask(TID_UI)` task that could run only on that blocked thread. Both sides hit the 5 s timeout; client disconnected and server's response write failed (`loop send response failed gle=0`). Fix: pump `runtime.RunMessageLoopFor()` while polling `WaitForResponse()`; preserve authenticated pipe, server-issued session, non-zero correlation ticket and host router ticket acceptance.
  4. **Shutdown AV (unresolved at c60c16a; under investigation):** `0xC0000005` occurs after test completion in both modes, so the shutdown sequence is not proven. Hypotheses under test: host-window destruction while CEF child browser windows still exist (smoke called `DestroyWindow(host)` before `runtime.Shutdown()`), or browser-close/CefShutdown callback ordering. Focused exception-address/module/stack/minidump and `SHUTDOWN_*` lifecycle diagnostics added in follow-up commit `a3ff6b8`; no exception suppression, no sandbox/security changes.
  5. **Real CEF child subprocess (not yet proven at c60c16a):** previous early-dispatch diagnostics opened the diag file only after `CefExecuteProcess`, so child `--type` markers were never captured. Follow-up commit `a3ff6b8` emits raw early entry/return markers before/after `CefExecuteProcess` and adds a dedicated `--real-child-dispatch` mode plus CI step using an actual CEF 156 bootstrap child launched by a local HTML navigation.
- **Classification remains PARTIAL.** No genuine IE-to-CEF runtime experiment dispatched; Level 2, Level 3 and standard-user operation unproven. No security settings disabled, no `--no-sandbox`, no registry writes, no unauthenticated IPC fallback, `IE-Reborn/Original/` untouched.

## 2026-12-27 addendum: a3ff6b8/52088596756 and 048eed0/52089601017 verification (CI green x86+x64, PARTIAL)

- **Commits and CI runs (exact hashes/URLs):**
  - `a3ff6b8` (`Add real CEF child dispatch proof, crash/shutdown diagnostics and test fixes`) — https://github.com/Playerz-4/ie-reborn/actions/runs/52088596756 — x86/x64: bridge PASS, subprocess probe PASS, real child PASS, smoke PASS (exit `0`); regression functional checks `RUNTIME_REGRESSION_FAILURES=0` but process exit `-1073741819` (`0xC0000005`) in `CefShutdown()`.
  - `048eed0` (`Complete CEF browser shutdown before CefShutdown and fail loudly if incomplete`) — https://github.com/Playerz-4/ie-reborn/actions/runs/52089601017 — **x86 and x64 both fully green**, all required steps `success`, final gate PASS.
- **Confirmed shutdown root cause from `52088596756` crash diagnostics (x86/x64):** exception address resolved inside `libcef.dll` during `SHUTDOWN_CEF_SHUTDOWN_BEGIN`; `SHUTDOWN_BROWSER_DRAIN_DONE` showed `all_closed=0 count=4`. `048eed0` diagnostics showed exact states at the first close pass: `[1:CREATED][2:CREATED][3:CREATING][4:CREATING]`, so `CefBrowserManager::CloseAllBrowsers()` rejected the two `CREATING` instances and the old drain loop (only `CefDoMessageLoopWork` + `Sleep`) neither dispatched Win32 messages nor retried closing newly created browsers. Calling `CefShutdown()` with live browser windows crashed in CEF.
  - Fix: shutdown now pumps both `CefDoMessageLoopWork()` and Win32 `PeekMessage/TranslateMessage/DispatchMessage`, retries `CloseAllBrowsers()` for `kCreating→kCreated` transitions, requires all instances `CLOSED` before `CefShutdown()`, returns `bool` from `Shutdown()` (`SHUTDOWN_END clean=1`), and fails explicitly with `SHUTDOWN_ABORT_CEF_SHUTDOWN_BROWSERS_OPEN` instead of masking an incomplete shutdown. No exceptions suppressed, no sandbox/security settings changed.
- **Verified `048eed0` / `52089601017` results (both x86 and x64):**
  - `SUBPROCESS_DISPATCH_PROBE_EXIT_CODE=0`; `real-child-dispatch` PASS with `REAL_CHILD_DISPATCH_EXIT_CODE=0`, `VERIFIED_CHILD_COUNT=1`, `CHILD_PROCESS_COUNT=5`, `RECURSIVE_BROWSER_INIT_COUNT=0`, `FORK_STORM_GUARD_TRIP=0`, `REAL_CHILD_SHUTDOWN_OK=1`.
  - `RUNTIME_REGRESSION_FAILURES=0`, `RUNTIME_REGRESSION_RESULT=PASS`, `SHUTDOWN_CLEAN=1`, `RUNTIME_REGRESSION_EXIT_CODE=0`; shutdown states progressed to `[1:CLOSED][2:CLOSED][3:CLOSED][4:CLOSED]`, `SHUTDOWN_CEF_SHUTDOWN_DONE ok=1`, `RUNWINMAIN_END rc=0`.
  - `IPC_HOST_SMOKE_RESULT=PASS`, `client_connected=1`, `nav_valid=1`, `client_ok=1`, `router_tickets=1`, `SHUTDOWN_CLEAN=1`, `RUNTIME_SMOKE_EXIT_CODE=0`; on x86 the trailing `loop recv failed: read failed gle=109` is normal client disconnect cleanup after acknowledgement.
  - `FINAL_BRIDGE=success`, `FINAL_SUBPROCESS_DISPATCH_PROBE=success`, `FINAL_REAL_CHILD_DISPATCH=success`, `FINAL_RUNTIME_REGRESSION=success`, `FINAL_SMOKE=success`, `SUBPROCESS_DISPATCH_EVIDENCE=PASS` with `browser_process_dispatch_ok=True`, `no_subprocess_early_fail=True`, `no_fork_storm_guard_trip=True`, `observed_type_arg_subprocess_marker=True`.
  - Real CEF 156 child-process dispatch independently proven: actual CEF-launched bootstrap child with `--type=utility` (NetworkService / ProcessorMetrics), parent PID == browser process PID, same `Phase75CIpcHostSmokeTests.exe`, matching x86/x64 arch, raw Win32 `EARLY_SUBPROCESS_ENTRY` and `EARLY_SUBPROCESS_RETURN` markers before/after `CefExecuteProcess`, `exit_code=0`, child `CHILD_EXIT_CODE=0`; no synthetic `--type` on the browser process and no fork-storm guard trip.
  - Artifact manifests truthful on both arches: all required logs/outcomes/diag/CEF log and host/smoke/bridge binaries `PRESENT`; `CRASH_DUMPS=NOT GENERATED`; `SHUTDOWN_LIFECYCLE_DIAG` points to `SHUTDOWN_*` markers. No secrets/tokens/keys logged (only CEF's generic built-in OAuth config warning).
  - Invariants preserved: CEF `156.0.35+Chromium 8078.149` version/SHA256 gate, sandbox ON with `bootstrap.exe`, `CefRuntime::EarlyExecuteSubprocessIfNeeded()` first in `RunWinMain`, authenticated named-pipe IPC, server-issued session IDs, ticket provenance/duplicate/cross-session/browser ownership checks, async browser creation, CEF UI-thread dispatch, session-close cleanup; no registry writes, no `--no-sandbox`, no `continue-on-error`, `IE-Reborn/Original/` untouched.
- **Classification remains PARTIAL.** Standalone Phase75C CEF 156 host, authenticated IPC, runtime regression and real CEF child-process dispatch now pass on both x86 and x64; genuine Internet Explorer-to-CEF runtime experiment (Level 2), Level 3 and standard-user operation are still unproven/unauthorized and no I.9.5 authorization is reused.

## 2026-12-27 final CI verification: d05458f146bca3fa83db31bd9f743d6fef87f0f4 / 52090246901 (x86+x64 green, PARTIAL)

- **Exact commit:** `d05458f146bca3fa83db31bd9f743d6fef87f0f4` on `phase75-ie-integration`; **CI run:** `52090246901` — https://github.com/Playerz-4/ie-reborn/actions/runs/52090246901 — **success on both x86 and x64** (all required steps `success`, final gate PASS).
- **Verified exit codes (x86 and x64):** `SUBPROCESS_DISPATCH_PROBE_EXIT_CODE=0`, `REAL_CHILD_DISPATCH_EXIT_CODE=0`, `RUNTIME_REGRESSION_EXIT_CODE=0`, `RUNTIME_SMOKE_EXIT_CODE=0`; `RUNTIME_REGRESSION_FAILURES=0`, `SHUTDOWN_CLEAN=1`, `client_ok=1`, `router_tickets=1`, `VERIFIED_CHILD_COUNT=1`, no `CRASH_*` lines.
- **Dispatch evidence (x86 and x64):** `browser_process_dispatch_ok=True`, `observed_type_arg_subprocess_marker=True`, `no_fork_storm_guard_trip=True`, `SUBPROCESS_DISPATCH_EVIDENCE=PASS` (now requires the observed real `--type` child marker).
- **Artifacts (x86 and x64):** no `=MISSING` entries; `CRASH_DUMPS=NOT GENERATED`; `SHUTDOWN_LIFECYCLE_DIAG` present. All required logs/outcomes/diag/CEF log and binaries PRESENT.
- **Classification remains PARTIAL.** Only standalone Phase75C CEF 156 host, authenticated IPC, runtime regression and real CEF child-process dispatch are proven on x86/x64. No genuine Internet Explorer-to-CEF runtime experiment (Level 2), Level 3, or standard-user claim; no I.9.5 authorization reuse; no security settings disabled; `IE-Reborn/Original/` untouched.

## 2026-12-27 I.9.6 Level 2 experiment attempt (B1/B2/B3 implemented, runtime BLOCKED)

- **Authorization (user-granted, exact):** YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT.
- **Code (phase75-ie-integration):** B1 durable CEF callback diagnostics + host [LEVEL2_EVIDENCE] correlation (9b6d94c, fixes 2e81817/1dc9d5e/3aae02a), B2 genuine-IE identity gate (exact canonical C:\Program Files\Internet Explorer\iexplore.exe path, native x64, x64 PE, WinVerifyTrust Microsoft Authenticode, SHA256, HWND-root-PID check; refuse/no-advise on failure), B3 gated real-CEF harness (	est-phase753i96-level2-genuine-ie-to-cef.yml / Development/Phase753I96/workflows/level2-genuine-ie-to-cef-runtime.yml). Harness fixes only: 8850673, 8cb5db8, 294a947, 4761311, 3c0c413, c35e708.
- **Build evidence:** Phase75C CEF host x64/x86 build+tests green on 1dc9d5e (includes B1/B2 C++): https://github.com/Playerz-4/ie-reborn/actions/runs/52107907330.
- **Authorized runtime attempts (no experiment executed):** 52109847585 (canceled/superseded), 52110912892 (canceled, CEF download hung), 52132827467 (failed, CEF download timeout 15m), 52137831929 (failed, CEF download timeout 30m), 52146679027 (failed, CEF download timeout 20m, head c35e708). All blocked before runtime job start by CEF 156 x64 archive download timeout on windows-2022; no IE PID/HWND/session/ticket/CEF callback/HTTP evidence produced.
- **Classification unchanged:** PARTIAL. No genuine IE→actual CEF runtime navigation proven. Level 3 / standard-user not claimed. No security invariants weakened; IE-Reborn/Original/ untouched.
- **Evidence:** Development/Phase753I96/reports/LEVEL2_GENUINE_IE_CEF_RUNTIME_REPORT.md (preflight preserved + experiment-blocked section).

---

## Factual cross-reference (Level 2 runtime experiment, 2026-12-27)

- Authorized run 52161478199 (phase75-ie-integration, 37a884d42a96f1b6c086609d948b46d047d37d0a, windows-2022) produced direct runtime evidence for: genuine x64 Microsoft-signed IE attach + BeforeNavigate2(seq=1) -> authenticated IPC session (3787081877207132394) + client_corr_ticket=1 -> host-owned router_ticket=1 (provenance=external_agent_correlation) -> external_browser_id=66130 mapped to manager_instance_id=1/cef_browser_id=1 -> CEF_DISPATCH + real OnBeforeBrowse for exact test URL -> loopback server logged HTTP 200 served (request_count=1). CEF reported OnLoadError ERR_CONNECTION_REFUSED/-102 and OnLoadEnd http_status=0 (no OnLoadStart/OnLoadEnd HTTP 200 callback). Host/agent shutdown clean (exit 0).
- Evidence artifact: level2-genuine-ie-to-cef-evidence on run 52161478199. Detailed acceptance matrix: Development/Phase753I96/reports/LEVEL2_GENUINE_IE_CEF_RUNTIME_REPORT.md section 11.
- Verdict: **LEVEL 2 PARTIAL** (chain proven through real CEF OnBeforeBrowse + loopback 200 served; strict CEF load-success callback criterion not met).

---

## Factual cross-reference (Level 2 endpoint-fix rerun, 2026-12-27)

- Run 52164196989 (phase75-ie-integration, 73c81d6, windows-2022) passed after endpoint lifecycle fix. Direct artifact evidence shows complete chain: genuine x64 Microsoft-signed IE (pid 5344 hwnd 66140) -> EVENT_ADVISE_SUCCESS + BeforeNavigate2 seq=2 exact URL -> authenticated IPC session 541961731525330759 + client_corr_ticket=2 -> host-owned router_ticket=1 (external_agent_correlation) -> external_browser_id=66140 mapped to manager_instance_id=1/cef_browser_id=1 -> CEF_DISPATCH -> real OnBeforeBrowse/OnLoadStart/OnLoadEnd (http_status=200) for exact test URL; loopback served GET 200 request_count=1. Host/agent clean exit 0.
- Root cause fixed: loopback endpoint no longer stops after first request (MaxRequests safety cap; harness-controlled shutdown).
- Detailed report: Development/Phase753I96/reports/LEVEL2_GENUINE_IE_CEF_RUNTIME_REPORT.md section 12. Verdict: **LEVEL 2 PASS**.

---

## Factual cross-reference (Post-fix verification rerun, 2026-12-30)

- Run 52736982043 (phase75-ie-integration, 73ccffa, includes 1a68fbd) post-fix verification PASS. Workflow summary: cef_on_before_browse=True, ALL_DIRECT_EVIDENCE_CHECKS=True. Artifact confirms full target-URL chain (genuine IE -> BeforeNavigate2 -> authenticated IPC session 12400585924628913882 -> router_ticket 2 / client_ticket 3 -> CEF browser 1 -> OnBeforeBrowse/OnLoadStart/OnLoadEnd http_status=200) and explicit endpoint cleanup (endpoint_stop_requested=Stop-Process, endpoint_exited=True). Previous Level 2 PASS (52164196989) remains valid.
