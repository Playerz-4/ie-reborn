# CEF Host IPC Integration (Phase 7.5.3A)

## Scope
`CefHostIpcBridge` is a host-side authenticated IPC handler for Phase 7.5.3A tests/integration. It does not launch real CEF, does not create a browser window, and does not claim CEF rendering integration.

## Responsibilities
- Implements `IpcServer::Handler` (`OnMessage`, `OnSessionOpened`, `OnSessionClosed`).
- Validates session/browser ownership and navigation request fields.
- Looks up ticket in existing `NavigationRouter`.
- Accepts only requests matching an existing ticket's browser instance and URL, and only for active ticket states (`Created`/`Routed`).
- Rejects duplicate ticket requests, unknown tickets, identity mismatch, inactive tickets, invalid URL, and browser-session ownership conflicts.
- Emits `NavigationAccepted` / `NavigationRejected` responses correlated to request `message_id` by server.
- Applies `NavigationCompleted` / `NavigationFailed` to router state.

## CEF process boundary (design constraint)
- CEF host is a separate process boundary from BHO; IPC is the only transport in this phase.
- CEF sandbox remains enabled by project constraint (no `--no-sandbox`, no sandbox disabling). This phase does not launch CEF, so no Chromium flags are set.

## Graceful shutdown / disconnect
- `IpcServer::Stop()` cancels accept/session IO and joins threads.
- `OnSessionClosed` clears session-owned browser/ticket mappings.

## Verification
- `Phase75IpcNavigationTests` exercises host accept/reject, duplicate navigation, host failure, multiple browser instances, browser shutdown, server shutdown/disconnect, timeout, and stress.
- CI: https://github.com/Playerz-4/ie-reborn/actions/runs/51565447881 (x86+x64 pass).
