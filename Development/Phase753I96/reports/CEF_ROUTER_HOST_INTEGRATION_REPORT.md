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
