# Phase 7.5.3I.9.5 — Evidence Index

## Scope
Authorized runtime executed (disposable windows-2022). No registry/security/account changes.

## Runs
- 51961122106: invalid (agent build failed; workflow did not fail-fast) — no runtime evidence.
- 51962485099: build failed (source include/unused warning).
- 51963712893: SUCCESS (build+tests+runtime). Ref `phase75-ie-integration` @ `493d1e0`. Auth `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE`.

## Evidence (final run 51963712893)
- `Development/Phase753I95/Rerun/51963712893/phase753i95-runtime/timeline.txt`
- `Development/Phase753I95/Rerun/51963712893/phase753i95-runtime/identity.txt`, `whoami_groups.txt`, `standard_user_status.txt`
- `Development/Phase753I95/Rerun/51963712893/phase753i95-runtime/hashes.txt`
- Agent logs: `x64_case_a_runtime.log`, `x64_case_b_runtime.log`, `x64_reconnect_runtime.log`, `x86_runtime.log` (show COM init, IE discovery, DWebBrowserEvents2 Advise, IPC connect/auth/session ready)
- Host logs: `host.log`, `host2.log`, `host3.log`, `ipc_host_side.log` (shows IPC_SESSION_READY + disconnect for all 4 agent sessions; no nav message received)
- ShellWindows/process snapshots: `x64_case_a_shellwindows.txt`, `x64_case_b_shellwindows.txt`, `x64_two_windows.txt`, `x64_case_a_iexplore.txt`

## Source / implementation
- `Development/Phase75/src/ipc/CefHostIpcBridge.h/.cpp` (opt-in external-ticket creation)
- `Development/Phase75/tests/external_agent_ipc_tests.cpp`
- `Development/Phase753I95/src/RebornIeIntegrationAgentI95.cpp`
- `Development/Phase753I95/src/IpcHostSmoke.cpp`, `LoggingBridge.h`
- `Development/Phase753I95/workflows/phase753i95-authenticated-ipc-runtime.yml`

## Validation
- CI (51963712893): Phase75IpcAuthTests PASS, Phase75IpcNavigationTests PASS, Phase75ExternalAgentIpcTests PASS (x64+x86). Builds PASS.
- Stage1Validation/I9Invariant/I6 tests PASS locally.

## Key finding
- IPC authentication/session establishment proven (agent+host). Genuine IE COM discovery+Advise proven. End-to-end navigation message delivery to router NOT proven because workflow did not trigger IE navigations (`no_ie_window` from ShellWindows helper).
