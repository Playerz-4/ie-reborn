# Clean-Room Implementation Plan (Phase 7.5.3H)

## Principle
- Independent clean-room implementation informed by Jade architecture/behavior only. No GPL source copying.
- Preserve ReB0rn routing/IPC/CEF/sandbox invariants.

## Target architecture
Genuine IE
  -> ReB0rn ATL BHO (existing CLSID) [IObjectWithSite + IDispatch/DWebBrowserEvents2]
      -> SetSite/Advise/BeforeNavigate2
      -> NavigationRouter (existing)
      -> NavigationTicket (existing)
      -> authenticated BhoIpcBridge (existing)
  -> ReB0rn ActiveX DocObject (separate CLSID) [IOleObject/IOleDocument/IOleDocumentView/IOleInPlace*/IOleCommandTarget/IServiceProvider/IObjectSafety]
      -> in-place document activation / host window
      -> CEF content integration (existing Phase75C host via IPC; no second nav system)

## Work packages
1. **ATL BHO (code)**
   - New ATL class using `CComObjectRootEx<CComSingleThreadModel>`, `CComCoClass`, `IObjectWithSiteImpl`, `IDispatch` (DIID_DWebBrowserEvents2).
   - Keep existing CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`.
   - SetSite: QI IWebBrowser2, store site/browser, AtlAdvise DWebBrowserEvents2, record evidence log.
   - Detach: AtlUnadvise, release browser/site/CP state, clear router/bridge state.
   - Invoke: handle BeforeNavigate2 (top-level only), NavigateComplete2, DocumentComplete, NavigateError, OnQuit; use NavigationRouter to decide; cancel only after accepted route handoff.
   - Reuse existing NavigationRouter/BhoIpcBridge (no second router).
2. **ActiveX DocObject (code)**
   - Separate CLSID (new, documented; does not replace BHO CLSID).
   - Implement real COM interfaces for activation/hosting (no fake success-only stubs): IOleObject, IOleInPlaceObject/ActiveObject, IOleDocument/IOleDocumentView(minimal viable), IOleCommandTarget, IServiceProvider, IObjectSafety, IPersistStreamInit/IPersistStorage minimal as required.
   - Real window: create child host window on in-place activation, size/focus/paint, host CEF content integration hook.
   - Clean destruction/reference counting.
3. **BHO-DocObject association**
   - BHO issues/propagates navigation ticket/context; DocObject binds to ticket/URL and connects to existing CEF host path.
   - Association keyed by browser/tab identity + ticket id; no duplicated ownership.
4. **Registration (dry-run only until authorized)**
   - Produce full x86/x64 registry set: COM CLSIDs/InprocServer32/ThreadingModel, BHO discovery key, implemented category (only if justified), PreApproved (only if justified), HKCU Ext\Settings Flags handling plan, DocObject registration.
   - Use proper registry views (RegCreateKeyEx with KEY_WOW64_32KEY/64KEY in scripts; no blind Wow6432Node string hacks).
5. **Validation (after separate authorization)**
   - Disposable GitHub-hosted windows-2022 only.
   - x86/x64 separate tests. Real IE runtime evidence only.

## Status in this turn
- Research/audit/reports: completed.
- Code: scaffolding/initial implementation to be added (ATL BHO + DocObject skeleton) without registry writes.
- Registry-writing/runtime IE activation experiments: NOT executed (requires separate explicit authorization).
