# BHO IPC Integration Report (Phase 7.5.3A)

## Integration point
- `RebornBHO` keeps existing `SetSite`/`IDispatch`/`BeforeNavigate2`/router flow (Phase 7.5.2).
- New optional bridge: `SetIpcBridgeForTest(std::shared_ptr<ipc::BhoIpcBridge>)` (test/integration seam).
- On `RouteDecision::kCancelAndRouteToCef`, BHO cancels IE navigation and calls `BhoIpcBridge::SendNavigationRequest(decision.ticket_id, browser_instance, url_utf8)`.
- If bridge is not configured (legacy 7.5.2 mode), BHO preserves previous behavior (no IPC, no ticket fail injected by bridge).
- If bridge is configured but unavailable, bridge fails the ticket (`ipc unavailable`).

## BhoIpcBridge behavior
- Connects on background thread (`ConnectThread`), not UI thread.
- `SendNavigationRequest` is non-blocking: validates, enqueues `IpcMessage` for writer thread.
- Duplicate suppression: in-flight set + seen-ticket set + router ticket-state guard.
- Tracks in-flight tickets with deadlines; monitor thread fails timed-out tickets.
- Handles disconnect (`OnDisconnect`) by failing in-flight tickets.
- Handles browser shutdown (`OnBrowserShutdown`) by failing browser-owned in-flight tickets.
- `ReportCompleted` / `ReportFailed` available for explicit status messages.

## Safety constraints
- No indefinite blocking on browser UI thread (IO in background threads; connect has bounded timeout).
- Does not auto-cancel IE when IPC unavailable by itself; cancellation only occurs on explicit router `kCancelAndRouteToCef` decision.
- Cleans up sessions/tickets on disconnect/shutdown.

## Verification
- Existing 7.5.1/7.5.2 suites preserved (BHO tests, router tests, event sink tests) pass in CI.
- Navigation integration tests cover accepted request, duplicate request rejection, browser shutdown, server shutdown/disconnect, timeout path, and multi-instance flow.
- CI: https://github.com/Playerz-4/ie-reborn/actions/runs/51565447881 (x86+x64 pass).
