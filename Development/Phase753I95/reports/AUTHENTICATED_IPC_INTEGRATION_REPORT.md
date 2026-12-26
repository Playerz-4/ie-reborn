# Phase 7.5.3I.9.5 — Authenticated IPC Integration Report (final for Case B fix)

## Status
**PASS for the genuine navigation-delivery chain (Case A, Case B, reconnect, x86).** Case B rejection fixed and independently runtime-verified.

Authorizations: `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE` (separate messages).
Final verification run: https://github.com/Playerz-4/ie-reborn/actions/runs/51973695088 (`phase75-ie-integration` @ `b2012de`).

## Root cause (Case B, run 51968874595)
- External-ticket bridge used client-supplied `ticket_id` as router lookup key. Case B reused correlation ticket_id=1, colliding with Case A router ticket 1 -> identity mismatch -> ROUTER_EVENT_REJECTED / NavigationRejected (type 6). Not an IPC auth failure.

## Fix
- `CefHostIpcBridge` external mode: host always creates host-owned router ticket (`CreateAndRoute`); client ticket_id is correlation only. Duplicate protection keyed by (session,browser,client_correlation_ticket). Ack echoes client correlation ticket_id; server preserves request message_id. Browser/session/URL/state validation preserved. (`c69263b`, hardened `4d5c41b`).

## Regression tests (CI PASS x64/x86, run 51973695088)
- `Phase75ExternalAgentIpcRegressionTests`: Case B collision (two sessions same correlation id=1 both accepted), duplicate rejected, different correlation accepted, browser/session mismatch rejected, ack correlation preserved.
- Also PASS: Phase75IpcAuthTests, Phase75IpcNavigationTests, Phase75ExternalAgentIpcTests.

## Runtime evidence (51973695088)
All cases: genuine `iexplore.exe`, COM advise, BeforeNavigate2 received, normalized, IPC send, host received+authenticated+validated, ROUTER_EVENT_ACCEPTED, agent ack type 5.
- Case A (x64): session 15042762494159261876 pid 1676; IE PID 3000 HWND 197042; nav `...?case=A&id=caseA-20261226161708-3e9b81be` ticket=1 ACCEPTED; nav2 ticket=2 ACCEPTED; second window HWND 131772 nav `...?case=Awin2&id=caseAwin2-ecaa8a96` ticket=3 ACCEPTED.
- Case B (x64, IE before agent): session 6863500698033712803 pid 3796; IE PID 7204 HWND 197420; nav `...?case=B&id=caseB-b8d102f8` ticket=1 ACCEPTED (previously rejected). Ack type 5.
- Reconnect (x64): session 8917247396538568517 pid 1368; IE PID 4456 HWND 262898; nav `...?case=reconnect&id=reconnect-95bcacbe` ticket=1 ACCEPTED.
- x86 agent: session 15138326315807465658 pid 3060 (x86); IE PID 6476 HWND 328522; nav `...?case=x86&id=x86-9d6ab15d` ticket=1 ACCEPTED.

## Correlation
- Session/browser/ticket/URL/PID/HWND correlated across agent logs, host log, and timeline.

## Standard-user limitation
- NOT PROVEN (GH Actions runner admin/High). No account/policy changes.

## Final classification
- **PASS** for Case B fix and for the proven navigation-delivery chain (genuine IE -> BeforeNavigate2 -> agent -> authenticated IPC -> IpcServer/CefHostIpcBridge -> NavigationRouter acceptance -> NavigationAccepted ack). Core I.9.5 gap closed; Case B regression covered by test+runtime.
