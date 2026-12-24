# Current ReB0rn Architecture Audit (Phase 7.5.3H)

## Inspected components (actual source)
- `Development/Phase75/src/bho/*`: `RebornBHO` (manual COM, IObjectWithSite + IOleCommandTarget + IDispatch), `RebornEventSink` (separate sink), `ClassFactory`, `BhoExports`, `Phase75BhoSkeleton.def`.
- `Development/Phase75/src/router/*`: `NavigationRouter`, `NavigationTicket` (existing navigation system).
- `Development/Phase75/src/ipc/*`: authenticated named-pipe IPC, bootstrap (DPAPI per-user), BhoIpcBridge/CefHostIpcBridge.
- `Development/Phase75C/*`: `RebornCefHostRuntime` / `RebornNavigationBridge` / `BrowserNavigationController` / `CefBrowserManager` (sandboxed CEF 156 host; sandbox ON).
- Existing CI/evidence: Phase75/75C builds pass; HKCU/HKLM disposable-runner COM activation S_OK; genuine IE module load/SetSite/BeforeNavigate2 NOT observed (Phase 7.5.3G).

## What exists / works (preserve)
- **BHO CLSID**: `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (`BhoCom.h`) — preserve.
- **NavigationRouter + NavigationTicket**: present and tested; single routing authority. Preserve; do not create second router.
- **Authenticated named-pipe IPC**: present (HMAC nonce proof, user/SID/session/PID checks, no unauth fallback). Preserve.
- **CEF 156 sandboxed host**: Phase75C host/runtime/bridge present; sandbox ON. Preserve.
- **Manual COM BHO**: implements IObjectWithSite/IDispatch/connection-point Advise/Unadvise/SetSite detach; BeforeNavigate2 top-level filtering and cancel-after-router-accept. Has tests.

## Gaps vs required IE integration architecture
1. **Not ATL-based**: current BHO is manual COM. Request requires proper ATL-based BHO.
2. **No separate ActiveX DocObject**: no DocObject COM class / no document-hosting interfaces / no in-place activation implementation.
3. **No BHO<->DocObject relationship**: no tab/document association beyond browser pointer.
4. **Registration incomplete**: no packaged registration for CLSID+InprocServer32+BHO discovery+categories+PreApproved+add-on settings+both arch views as an installable system. Previous experiments registered minimal keys manually only.
5. **No IE discovery/loading evidence**: genuine IE did not load DLL under tested HKCU/HKLM minimal registration.
6. **No x86/x64 registration productization**: builds exist for both arches but no arch-correct registration workflow.
7. **No Protected Mode/EPM compatibility evidence**: no tested low-rights/AppContainer design; must not disable PM/EPM.

## Retain vs restructure
- **Retain**: NavigationRouter/NavigationTicket, IPC protocol/auth/bootstrap, CefHostIpcBridge, Phase75C host/runtime, BHO CLSID, existing BHO tests, security constraints.
- **Restructure/add**: introduce ATL-based BHO COM class (same CLSID) using existing router/IPC; add separate DocObject COM class (new CLSID, documented); add registration manifest/rgs/installer scripts (dry-run first); add explicit BHO-DocObject association; add instrumentation for real IE runtime evidence.
- **Do not do now**: registry writes (needs separate explicit authorization for expanded set); no school-laptop changes.

## Risk notes
- ATL conversion can affect build/toolchain; keep old tests/build targets intact.
- DocObject "actual document hosting" is non-trivial; must not be faked.
- IE11 on Server 2022 may block BHOs by policy/PM/EPM/add-on state; diagnosis must be evidence-based.
