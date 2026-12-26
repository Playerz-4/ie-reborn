# Phase 7.5.3I.9.5 — Authenticated IPC Integration Report

## Status
**RUNTIME EXECUTED (authorized). Outcome: PARTIAL->PASS for the core navigation-delivery chain (proven in Case A, Reconnect, x86); one case (Case B) exposed a bridge ticket-collision bug which was fixed in code but not yet rerun.**

Authorizations: `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE` (separate messages).
Final evidence run: https://github.com/Playerz-4/ie-reborn/actions/runs/51968874595 (`phase75-ie-integration` @ `1a956dd` workflow/source base; runtime built from checked-out ref). Prior invalid/failed runs: 51961122106, 51962485099, 51963712893 (nav trigger failed), 51967556358 (workflow quoting bug).

## 1. Executive summary
- The complete genuine IE navigation-delivery chain was proven end-to-end in 3 cases (x64 Case A including 2 windows, host-restart/reconnect, x86 agent): genuine `iexplore.exe` -> IWebBrowser2 COM navigation (Navigate2) -> actual BeforeNavigate2 event -> agent normalization -> authenticated IPC send/ack -> IpcServer receive+auth+validate -> CefHostIpcBridge -> NavigationRouter explicit acceptance.
- Case B (IE-before-agent, same host after Case A) was rejected by router due to external-ticket collision (client-supplied seq reused as ticket key collided with existing router ticket). Fix committed (`CefHostIpcBridge`: in external mode host always creates router ticket; client ticket is correlation only). Fix not runtime-rerun.
- No registry writes, no security changes, no CEF rendering.

## 2. Why old trigger failed
- Run 51963712893: timeline showed `no_ie_window` for all nav attempts, but ShellWindows snapshot and agent logs proved genuine IE existed and was advised. One-shot ShellWindows lookup in workflow failed to navigate; no BeforeNavigate2 fired. Test-trigger failure, not IPC/router defect.

## 3. Fix applied
- Workflow: deterministic local loopback page, bounded wait for `EVENT_ADVISE_SUCCESS`, retrying ShellWindows COM `Navigate2` on genuine `iexplore.exe`, unique nav IDs, clear failures. No synthetic router/IPC injection.
- Agent: preserves full URL (userinfo stripped) for evidence correlation.
- Bridge fix (post-run): external mode always creates router ticket (client ticket correlation only).

## 4. Build/automated tests (51968874595)
- x64/x86 builds PASS. IPC auth/navigation/external-agent IPC tests PASS (x64+x86). Stage1Validation/I9Invariant/I6 PASS.

## 5. Runtime evidence (51968874595)

### Case A (x64, agent before IE) — PASS (complete chain)
- Agent pid 2132 x64, session 5587682960793015706. COM init STA. Genuine IE discovered: `C:\Program Files\Internet Explorer\iexplore.exe` PID 6396 HWND 131552. EVENT_ADVISE_SUCCESS cookie 4.
- Nav 1: BeforeNavigate2 seq=1 url=`http://127.0.0.1:31337/nav?case=A&id=caseA-20261226153716-bcc6e8d2` browser=131552 ticket=1. IPC_MESSAGE_SEND/ACK type=5 ticket=1. Host: RECEIVED type=4 session=5587682960793015706 browser=131552 ticket=1 pid=2132; AUTHENTICATED; VALIDATED; ROUTER_EVENT_RECEIVED; ROUTER_EVENT_ACCEPTED.
- Nav 2: seq=2 url `...?case=A2&id=caseA-20261226153716-bcc6e8d2-2` same browser; host accepted ticket=2.
- Second IE window: HWND 131768 attached; seq=3 url `...?case=Awin2&id=caseAwin2-15518f5a` browser=131768 ticket=3; host accepted.

### Case B (x64, IE before agent) — PARTIAL (chain reached router, rejected by bug)
- Agent pid 4460, session 14833628557968880274. Genuine IE PID 8032 HWND 262946 advised. BeforeNavigate2 seq=1 url `...?case=B&id=caseB-0e0af736` sent ticket=1 browser=262946. Host authenticated/validated but ROUTER_EVENT_REJECTED (type=6 ack). Cause: external-ticket mode looked up client ticket_id=1 which collided with Case A router ticket 1 (identity mismatch). Fixed in code.

### Reconnect after host restart (x64) — PASS
- Agent pid 6348, session 2136576344527705038 (new session after host restart). Genuine IE PID 8308 HWND 262296 advised. BeforeNavigate2 seq=1 url `...?case=reconnect&id=reconnect-...` sent/ack type=5. Host authenticated/validated/ROUTER_EVENT_ACCEPTED browser=262296 ticket=1.

### x86 agent — PASS
- Agent pid 5032 arch=x86, session 6114291523870447018. Genuine IE PID 8280 HWND 263046 advised. BeforeNavigate2 seq=1 url `...?case=x86&id=x86-...` sent/ack type=5. Host authenticated/validated/ROUTER_EVENT_ACCEPTED browser=263046 ticket=1.

## 6. Evidence correlation
- Agent and host correlate by session id, browser instance id, ticket/correlation id, and PID. URLs/timestamps match.

## 7. Standard-user limitation
- NOT PROVEN (`runnervm4wwbs\runneradmin`, admin=True). No account/policy changes.

## 8. Security
- No registry writes, no policy/Defender/ASR/UAC/EPM/sandbox changes. No unauthenticated IPC fallback.

## 9. Remaining blockers
- Case B rejection fix (external-ticket collision) committed but not runtime-rerun.
- Standard-user not proven.
- Typed lifecycle forwarding out of scope.

## 10. Final outcome
- **Core gap (genuine IE nav -> BeforeNavigate2 -> agent -> authenticated IPC -> host auth/validate -> router acceptance): PASS (proven Case A/reconnect/x86).**
- **Overall phase run: PARTIAL** due to Case B rejection from identified/fixed bridge bug; rerun recommended for clean full-matrix PASS.
