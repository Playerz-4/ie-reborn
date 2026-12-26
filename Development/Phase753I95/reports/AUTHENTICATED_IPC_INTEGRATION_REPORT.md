# Phase 7.5.3I.9.5 — Authenticated IPC Integration Report

## Status
**RUNTIME EXECUTED (authorized). Outcome C — Partial (IPC auth proven; navigation message delivery not proven due to workflow navigation trigger failure).**

Authorization: `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE`.
Runs: 51961122106 (invalid - agent build failed, workflow did not fail-fast), 51962485099 (build fail - source bug), 51963712893 (success build/tests/runtime job; runtime evidence partial). Final evidence run: https://github.com/Playerz-4/ie-reborn/actions/runs/51963712893 (ref `phase75-ie-integration` @ `493d1e0`).

## 1. Executive summary
- Reused existing Phase 7.5 authenticated named-pipe IPC (no new protocol, no fallback). External agent (`RebornIeIntegrationAgentI95`) discovered genuine IE, acquired IWebBrowser2, advised DWebBrowserEvents2, and successfully authenticated to existing IPC host (session ready confirmed by both agent and host logs). x64 and x86 agent builds both authenticated.
- **Navigation event delivery to router NOT proven in runtime:** workflow's Shell.Application navigation trigger reported `no_ie_window` (script issue), so no BeforeNavigate2 events were fired/captured; host side log shows no `IPC_MESSAGE_RECEIVED`/`ROUTER_EVENT_ACCEPTED`. Synthetic unit test (`Phase75ExternalAgentIpcTests`) passed in CI (authenticated external-agent nav -> router accepted), but that is not genuine IE runtime proof.
- No registry writes, no security changes, no CEF rendering.

## 2. Previous X1 evidence
- I.9.4.2 run 51952900712 (Outcome B): genuine IE COM integration proven.

## 3. Existing IPC architecture (reused)
- `IpcServer/Client/Auth/Crypto/Identity/Protocol/Bootstrap/NamedPipe`, `CefHostIpcBridge`, `NavigationRouter` (Phase75). CNG HMAC-SHA256, DPAPI bootstrap, OS identity checks, nonce/session/message validation, replay/duplicate/expiry/size/URL validation.

## 4. IPC topology
- Genuine IE -> `RebornIeIntegrationAgentI95` (per-user STA, COM) -> bounded queue -> existing `IpcClient` -> authenticated named pipe -> `IpcServer` -> `LoggingBridge/CefHostIpcBridge`(external-ticket mode) -> `NavigationRouter`.

## 5. Authentication implementation reused
- Unchanged existing auth/crypto/identity/bootstrap/protocol. No fallback.

## 6. Navigation event contract
- BeforeNavigate normalized and forwarded as existing `kNavigationRequest` (browser_instance_id + seq correlation + URL). NC2/DC/OnQuit logged locally only (protocol extension needed).

## 7. Integration Agent IPC client
- `Development/Phase753I95/src/RebornIeIntegrationAgentI95.cpp` (COM STA + worker-thread IPC, bounded queue, reconnect).

## 8. Event queue
- Bounded 512, explicit drop log.

## 9. IPC receiver integration
- `IpcHostSmoke` + `LoggingBridge` wrapping existing `IpcServer`/`CefHostIpcBridge`/`NavigationRouter`.

## 10. Navigation Router integration
- Opt-in external-ticket creation in `CefHostIpcBridge` (default unchanged). Runtime router acceptance not observed (no message delivered).

## 11. x86 build
- PASS (CI). `RebornIeIntegrationAgentI95.exe` SHA256 `A2AF07F37A25B130F8379295437AC953B16D0D7C76D815CCFA76C971018639A8` (146944). Host smoke `366D2CBFC7EACB5A6160885DBD179DB92847CE1BC7AF2AD8D840A6D1E34331F9`.

## 12. x64 build
- PASS (CI). `RebornIeIntegrationAgentI95.exe` SHA256 `F2F6A4A545E04CCAD3D4A7842D969B592865D5298843C558A637468089D04FD6` (167936). Host smoke `1E850DEB69222FEDFCB035E80BF864C81A099CE931CD9DA40A3B51B9EFD6D54C`.

## 13. Automated tests
- CI (x64+x86): `Phase75IpcAuthTests` PASS, `Phase75IpcNavigationTests` PASS, `Phase75ExternalAgentIpcTests` PASS.
- Stage1Validation PASS; I9 invariant PASS; I6 rollback/scope 8/8 PASS.

## 14. Runtime experiment results (run 51963712893)
- Agent started (x64 case A pid 6836, case B 4812, reconnect 7144; x86 agent 2008). COM_INITIALIZE_SUCCESS. Genuine IE discovered (`C:\Program Files\Internet Explorer\iexplore.exe`, HWND/PID logged). EVENT_ADVISE_SUCCESS (cookies logged). Multiple IE windows attached in case A.
- **Navigation events:** none received (workflow navigation helper could not find IE ShellWindows window; timeline shows `no_ie_window` for all nav attempts). No `NAVIGATION_EVENT_RECEIVED`/`IPC_MESSAGE_SEND` in agent logs.
- Reconnect: host restarted (new pipe/bootstrap session), agent reconnected and authenticated (new session id) — IPC reconnect/auth proven at session level.

## 15. Authentication results
- PASS (runtime). Agent logs: `IPC_CONNECT_BEGIN`, `IPC_AUTHENTICATION_SUCCESS`, `IPC_SESSION_READY` for all 4 cases (x64 A/B, reconnect, x86). Host side log confirms `IPC_SESSION_READY` for all 4 sessions (pids 6836, 4812, 7144, 2008) and clean disconnects.

## 16. Navigation event delivery results
- **NOT PROVEN.** No nav triggered; no IPC message send/ack; no host `IPC_MESSAGE_RECEIVED`/`ROUTER_EVENT_ACCEPTED`.

## 17. Multiple-window behavior
- Agent attached to 2 IE windows in case A (EVENT_ADVISE_SUCCESS for both). No nav events delivered.

## 18. Reconnection behavior
- PASS at auth/session level: after host restart, agent connected/authenticated to new host session (session 12687349527713071125). No nav delivery tested.

## 19. Standard-user limitations
- `STANDARD_USER_VERIFICATION_NOT_AVAILABLE` (runner `runnervm4wwbs\runneradmin`, admin=True, High Mandatory Level). No account/policy changes.

## 20. Security review
- No new protocol; no fallback; no unauthenticated channel. Existing auth/replay/size/URL validation retained. No secrets logged. URL redaction in logs. No registry/security/CEF sandbox changes.

## 21. Remaining blockers
- Genuine IE navigation event delivery through authenticated IPC to router not runtime-proven (workflow nav trigger failed; needs rerun with fixed navigation trigger).
- Standard-user not proven.
- Typed lifecycle event forwarding (NC2/DC/OnQuit) not implemented in protocol.

## 22. Recommended next phase
- Rerun I.9.5 runtime with fixed navigation trigger (same authorization scope) to obtain end-to-end nav delivery evidence. If Outcome A: proceed to I.9.6 planning (CEF host integration) only after independent proof; do not claim CEF rendering inside IE.

## Result classification
**Outcome C — Partial message delivery/integration (session/auth proven; navigation delivery not demonstrated).**
- Genuine IE events captured: **not demonstrated** (no nav triggered). COM attach/discovery: PASS.
- Integration Agent authenticates with IPC host: **PASS**.
- Messages sent/received/validated by router: **NOT PROVEN**.
- Browser identity preserved in delivery: **NOT PROVEN**.
