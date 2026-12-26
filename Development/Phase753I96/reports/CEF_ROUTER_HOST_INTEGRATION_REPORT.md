# Phase 7.5.3I.9.6 — Navigation Router ↔ CEF 156 Host Integration (Stage 1)

## Status
**PARTIAL (implementation + existing CI smoke coverage; no new authorized genuine-IE/CEF runtime experiment dispatched).**

## 1. Existing CEF architecture discovered
- **CEF 156 host/runtime:** `Development/Phase75C` (`RebornCefHostRuntime`, `RebornNavigationBridge`, `StandaloneBrowserWindow`, `Phase75CHostMain`).
- **CEF engine layer:** `Development/Phase73E` (`CefRuntime`/`CefLifecycleManager`, `CefBrowserManager`, `CefBrowserClient`, `CefBrowserInstance`, `BrowserNavigationController`, `BrowserHostWindow/Layout`).
- **CEF version gate:** Phase75C CMake requires exact CEF 156.0.35 + Chromium 156.0.8078.149 (`cef_version.h` check; sandbox ON; bootstrap.exe; no `--no-sandbox`).
- **IPC/router:** Phase75 `IpcServer/Auth/Crypto/Identity/Protocol/Bootstrap`, `NavigationRouter`, `CefHostIpcBridge` (I.9.5 hardened).
- **Existing flow in Phase75C:** `IpcServer` -> `RebornCefHostRuntime::HandleNavigationRequest` -> `RebornNavigationBridge` -> `BrowserNavigationController::Navigate` -> CEF `CefFrame::LoadURL` on CEF browser instance. Message loop pumps `CefDoMessageLoopWork()`.

## 2. Proposed integration design (implemented minimally)
- Keep Phase75C as CEF host owner. No new IPC protocol, no second router.
- External-agent compatibility in Phase75C runtime handler:
  - If incoming ticket exists in router: validate/navigate existing ticket (BHO/internal path).
  - If ticket is missing/zero (external-agent correlation or standalone): host creates host-owned router ticket via `NavigateNewTicket` (router remains authority) then navigates CEF.
  - Client correlation ticket_id preserved in ack; host-owned ticket tracked internally.
  - Duplicate protection keyed by (session,browser,client_correlation_ticket); session/browser ownership preserved.
- Browser-instance association: map external source browser_instance_id -> CEF browser instance id.
  - Direct match if IDs equal (existing smoke path).
  - First unmapped external browser maps to initial CEF browser (backward compat).
  - Additional external browsers create dedicated CEF browser instances (when host window exists). Mapping cleaned best-effort on session close logic remains bounded.

## 3. Source changes
- `Development/Phase75C/src/runtime/RebornCefHostRuntime.h/.cpp`: external-ticket compatibility, correlation-preserving ack, duplicate/collision-safe handling, external->CEF browser mapping, session cleanup for seen client requests, initial window bounds stored.

## 4. CEF 156 version verification
- Enforced by `Development/Phase75C/CMakeLists.txt` at configure time (exact 156.0.35 / 8078.149). CI workflow downloads pinned SHA256-verified CEF standard distribution for x86/x64.

## 5. Browser-instance association
- Explicit map `external_browser_id -> cef_instance_id` in runtime (mutex-protected). No confusion of IE HWND-derived id with CEF browser id; mapping resolves before navigation. Stale/duplicate mapping guarded.

## 6. Threading and lifecycle handling
- CEF UI/message-loop pumping remains in host/main runtime (`CefDoMessageLoopWork` + Win32 pump). Navigation dispatch uses existing BrowserNavigationController on CEF browser/frame API path. No COM/IPC callback blocks on page load; request returns accepted/rejected after dispatch.

## 7. Automated-test results
- Local: no MSVC/CEF. Static review only.
- CI (existing push-triggered `build-phase75c-cef-host.yml`): expected to run Phase75CNavigationBridgeTests and real CEF host+authenticated IPC smoke (sandbox ON, continue-on-error recorded) for x86/x64. Results must be read from CI after push.

## 8. x64/x86 build results
- Pending/CI-driven (CEF workflow triggered by push to phase75-ie-integration).

## 9. Actual runtime navigation evidence
- Existing Phase75C smoke test (controlled local client, not genuine IE): authenticated IPC -> router-created ticket -> CEF navigation dispatch to `about:blank` (sandbox ON). Prior phase evidence in Phase75C reports; this run's CI evidence to be attached.

## 10. Router-to-CEF dispatch evidence
- Code path present (`RebornCefHostRuntime` -> `RebornNavigationBridge` -> `BrowserNavigationController::Navigate` -> `LoadURL`). Runtime proof for external-agent-originated request: **not executed**.

## 11. CEF navigation lifecycle evidence
- CEF client callbacks exist in Phase73E (`OnLoadingStateChange/OnLoadStart/OnLoadEnd/OnLoadError/OnTitleChange`). Not newly runtime-captured for I.9.6 external-agent chain.

## 12. Whether rendering inside genuine IE was achieved
- **No (Level 3 not achieved / not tested).** Level 2 (actual CEF navigation) only partially evidenced by existing controlled smoke, not for genuine-IE external-agent chain. Level 1 (router dispatch) code path exists.

## 13. Standard-user verification status
- NOT PROVEN.

## 14. Commit/report locations
- This report: `Development/Phase753I96/reports/CEF_ROUTER_HOST_INTEGRATION_REPORT.md`
- Code: `Development/Phase75C/src/runtime/RebornCefHostRuntime.*`

## 15. Final outcome classification
**PARTIAL.** Router-to-CEF dispatch path exists and is hardened for external-agent ticket semantics; existing CEF smoke CI provides controlled evidence. Genuine-IE -> I.9.5 path -> CEF host actual navigation not runtime-proven in this phase.

## 16. Remaining blockers / next phase
- Need authorized runtime experiment to prove external-agent-originated genuine IE navigation reaches CEF host and CEF reports navigation lifecycle (Level 2) with correlation.
- Need separate design+proof for Level 3 (CEF content visibly rendered in genuine IE content area) - do not claim.
- Standard-user proof separate.
