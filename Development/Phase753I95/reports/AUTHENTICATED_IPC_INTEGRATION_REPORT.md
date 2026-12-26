# Phase 7.5.3I.9.5 — Authenticated IPC Integration Report (Stage 1)

## Status
**STAGE 1 PREPARED / IMPLEMENTED (no runtime dispatched).** Runtime workflow is gated and was not dispatched. Separate authorization required: `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE`.

## 1. Executive summary
- Reused existing Phase 7.5 authenticated named-pipe IPC (no new protocol, no fallback auth). Added a minimal external-agent integration path: `RebornIeIntegrationAgentI95` captures genuine IE DWebBrowserEvents2 events and forwards normalized BeforeNavigate events through existing `IpcClient` after bootstrap+HMAC handshake; host side uses existing `IpcServer` + `CefHostIpcBridge` + `NavigationRouter`.
- Small explicit bridge extension: `CefHostIpcBridge` now supports an opt-in `allow_external_ticket_creation` mode for authenticated external-agent navigation requests (agent does not possess pre-created router ticket). Default mode remains unchanged for existing BHO/host tests.
- No runtime proof yet (Stage 1). No registry writes, no security changes, no CEF rendering changes.

## 2. Previous X1 evidence
- I.9.4.2 run 51952900712 (Outcome B): genuine IE COM integration proven (discovery, IWebBrowser2, DWebBrowserEvents2, Advise, correct BeforeNavigate2 URL, NC2/DC, multi-window, restart, x86+x64). Standard-user NOT proven (admin runner). See `Development/Phase753I942/reports/*` and `Rerun/51952900712/*`.

## 3. Existing IPC architecture (inspected)
- Server: `Development/Phase75/src/ipc/IpcServer.h/.cpp` (`IpcServer`, named pipe, OS identity + HMAC nonce handshake, session/message validation, handler dispatch).
- Client: `Development/Phase75/src/ipc/IpcClient.h/.cpp` (`IpcClient`, connect/auth, background read/write, SendAsync).
- Auth/crypto/identity: `IpcAuth.*`, `IpcCrypto.*` (CNG RNG/HMAC-SHA256), `IpcIdentity.*` (SID/session/PID/image/pipe name), DPAPI bootstrap key protection.
- Protocol/framing: `IpcProtocol.*` (magic/version/header, nonce payloads, URL validation, monotonic IDs, size limits).
- Bootstrap: `IpcBootstrap.*` (per-user `%LOCALAPPDATA%\IE-Reborn\` DPAPI-protected pipe name + protected key; no registry).
- Host bridge: `CefHostIpcBridge.*` (validates ticket/browser/session binding, routes to `NavigationRouter`, replies accepted/rejected; no CEF launch).
- Router: `router/NavigationRouter.*` existing ticket/state/URL policy.
- Existing tests: `Phase75/tests/ipc_auth_tests.cpp`, `Phase75/tests/ipc_navigation_tests.cpp`.

## 4. IPC topology (I.9.5)
- Genuine IE (`iexplore.exe`) —COM→ `RebornIeIntegrationAgentI95.exe` (per-user, STA) —normalized nav event queue→ existing `IpcClient` —authenticated named pipe (existing protocol)—> `IpcServer` —> `LoggingBridge`/`CefHostIpcBridge` (external-ticket mode) —> existing `NavigationRouter`.
- Bootstrap discovery: host writes DPAPI-protected bootstrap (`DefaultBootstrapPath()`); agent reads it. No registry.
- Session key generated server-side (existing), protected via DPAPI bootstrap; client authenticates with HMAC nonce proof.

## 5. Authentication implementation reused
- Reused unchanged: CNG HMAC-SHA256, nonce handshake, session id/message id, OS identity checks (same user/session/image policy as configured), DPAPI bootstrap, replay/duplicate/expiry checks, strict framing/URL validation, no remote clients, no fallback.

## 6. Navigation event contract
- Agent normalizes COM events into local struct (event type, URL, browser hwnd/pid/exe/arch, seq, timestamp). For IPC (current protocol) BeforeNavigate is forwarded as `kNavigationRequest` with browser_instance_id (derived from HWND) + agent seq as ticket correlation + URL payload. Other events (NavigateComplete/DocumentComplete/OnQuit) logged locally; full typed forwarding requires protocol extension (future, not done here to avoid new protocol).

## 7. Integration Agent IPC client
- New: `Development/Phase753I95/src/RebornIeIntegrationAgentI95.cpp` + `AgentIpcBridge.h` (supporting) / inline forwarder in agent.
- Connects via existing `IpcClient`, reads bootstrap, authenticates, forwards queued BeforeNavigate events, reconnects on disconnect. COM STA thread only enqueues; pipe I/O on worker thread.

## 8. Event queue
- Bounded in-memory deque (512). Overflow drops with explicit log (`IPC_EVENT_DROPPED`). No silent loss without log. No COM callback blocking.

## 9. IPC receiver integration
- `Development/Phase753I95/src/IpcHostSmoke.cpp` + `LoggingBridge.h` wrap existing `IpcServer` + `CefHostIpcBridge`(external-ticket mode) + `NavigationRouter`. Logs IPC_MESSAGE_RECEIVED/AUTHENTICATED/VALIDATED and ROUTER_EVENT_RECEIVED/ACCEPTED.

## 10. Navigation Router integration
- Reused existing `NavigationRouter::CreateAndRoute` in external-ticket mode when ticket not pre-created; preserves browser instance + URL validation. No CEF launch.

## 11. x86 build
- Not built locally (no MSVC in this shell). Workflow builds x86.

## 12. x64 build
- Not built locally. Workflow builds x64.

## 13. Automated tests
- Added `Phase75/tests/external_agent_ipc_tests.cpp` (authenticated external-agent-style client -> IpcServer -> CefHostIpcBridge(external-ticket) -> NavigationRouter; accepts nav, records browser instances). Wired into Phase75 CMake.
- Stage1 static validation PASS; I9 invariant PASS; I6 rollback/scope 8/8 PASS.
- Existing IPC auth/navigation tests to be run by workflow (not executed locally here).

## 14-19. Runtime / auth / delivery / multi-window / reconnect / standard-user
- NOT EXECUTED (Stage 1). Standard-user expected unavailable on GH Actions admin runner.

## 20. Security review
- No new protocol; no weaker fallback; no unauthenticated channel. Existing auth/replay/size/URL validation retained. No secrets logged. URL logs redact query/fragment/userinfo. No registry writes, no injection, no security setting changes, no CEF sandbox changes.

## 21. Remaining blockers
- Runtime not executed/authorized.
- Standard-user proof unavailable on admin runner.
- External-agent BeforeNavigate forwarded; complete typed event forwarding (NC2/DC/OnQuit) needs protocol/schema extension (design decision) — logged locally now.
- Local MSVC build not run in this environment; CI workflow will build.

## 22. Recommended next phase
- After separate authorization, run gated workflow. If Outcome A/B: Phase 7.5.3I.9.6 planning (CEF host integration) only after independent proof; do not claim CEF rendering inside IE.

## Exact runtime experiment plan
- Workflow: `Development/Phase753I95/workflows/phase753i95-authenticated-ipc-runtime.yml` (gate `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE`).
- Build x86+x64; run existing IPC auth/navigation tests + external-agent IPC test; record hashes.
- Start host (x64), run agent-before-IE, IE-before-agent, host-restart/reconnect, x86 agent case; capture agent logs, host logs, shellwindows/process/timeline, identity/groups.
- No registry/security/account changes.

## Result classification (Stage 1)
**Outcome E — Inconclusive (implementation/prep only; runtime not executed).**
