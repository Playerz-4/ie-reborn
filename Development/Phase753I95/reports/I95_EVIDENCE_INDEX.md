# Phase 7.5.3I.9.5 — Evidence Index

## Final evidence run
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51968874595
- Auth: `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE`
- Ref: `phase75-ie-integration` @ `1a956dd` (source/workflow); fix commit after run: `ad4e96d` (bridge collision)

## Evidence (51968874595)
- `Development/Phase753I95/Rerun/51968874595/phase753i95-runtime/timeline.txt`
- `identity.txt`, `whoami_groups.txt`, `standard_user_status.txt`, `hashes.txt`
- Agent logs: `x64_case_a_runtime.log`, `x64_case_b_runtime.log`, `x64_reconnect_runtime.log`, `x86_runtime.log`
- Host logs: `ipc_host_side.log`, `host*.log`
- ShellWindows/process snapshots: `x64_case_a_shellwindows.txt`, `x64_case_b_shellwindows.txt`, `x64_two_windows.txt`, `x64_case_a_iexplore.txt`

## Chain proof (Case A/reconnect/x86)
- BeforeNavigate2 received by agent (URL+seq+browser+PID/HWND) -> normalized -> IPC_MESSAGE_SEND -> IPC_MESSAGE_ACKNOWLEDGED type=5 -> host IPC_MESSAGE_RECEIVED/AUTHENTICATED/VALIDATED -> ROUTER_EVENT_RECEIVED/ACCEPTED (matching session/browser/ticket).

## Case B anomaly
- Router rejected due ticket-id collision in external mode; bridge fix committed (`Development/Phase75/src/ipc/CefHostIpcBridge.cpp`).
