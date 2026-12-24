# Runtime Test Report (Phase 7.5.3C)

## Automated tests added
- `Phase75CNavigationBridgeTests` (unit): router creates ticket, ticket routed/completed, invalid scheme rejected.
- `Phase75CIpcHostSmokeTests` (real CEF + real IPC, sandbox ON, controlled client): CEF init, hidden-host-window browser creation, authenticated named-pipe IPC connect, navigation request accepted by real host, shutdown. **Controlled local test client, NOT genuine IE.**

## CI (actual)
- Workflow: `.github/workflows/build-phase75c-cef-host.yml`
- Green run: https://github.com/Playerz-4/ie-reborn/actions/runs/51588587693 (commit `836df3c`, x86+x64 SUCCESS)
- x86: configure/build PASS, `Phase75CNavigationBridgeTests` PASS, `Phase75CIpcHostSmokeTests --ipc-host-smoke` PASS (sandbox ON)
- x64: configure/build PASS, `Phase75CNavigationBridgeTests` PASS, `Phase75CIpcHostSmokeTests --ipc-host-smoke` PASS (sandbox ON)
- Prior failed runs (fixed): 51579924381 (compile: RouterDecision/RouterResult mismatch), 51581215743/51581780885 (compile: missing CefDoMessageLoopWork include + x64 HMENU cast warning), 51587113684 (link: host/smoke were EXE instead of CEF bootstrap DLL targets)

## Verified by this evidence
- Real CEF runtime initializes (sandbox ON, bootstrap model) on CI Windows runners.
- Real CEF browser instance creation succeeds (hidden host window).
- Authoritative Phase75 NavigationRouter ticket creation/validation works.
- Authenticated named-pipe IPC client/server round trip works against real CEF host runtime.
- CEF shutdown completes.

## Not verified
- Visual screenshots/rendering of webpage pixels.
- Multi-tab runtime.
- Back/forward/reload/stop UI runtime behavior.
- Renderer termination handling.
- Reconnection/disconnect stress beyond existing Phase75 IPC tests.
- Standard-user `%LOCALAPPDATA%` desktop deployment/startup.
- Genuine IE-originated IPC / BHO load.
