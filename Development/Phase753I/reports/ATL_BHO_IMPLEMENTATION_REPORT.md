# ATL BHO Implementation Report (Phase 7.5.3I)

## Implemented (code)
- New clean-room ATL BHO: `Development/Phase75/src/atl/AtlBho.h/.cpp`, class `RebornAtlBho`.
- Existing CLSID preserved: `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`.
- COM/ATL: `CComObjectRootEx<CComSingleThreadModel>`, `CComCoClass`, `IObjectWithSiteImpl`, `IDispatch` (DWebBrowserEvents2 DIID in COM map).
- SetSite: stores site, QIs IWebBrowser2, captures browser HWND as instance id, advises DWebBrowserEvents2 via connection point; detaches on null site.
- Detach: unadvises, releases CP/browser, logs.
- Events handled: `DISPID_BEFORENAVIGATE2`, `DISPID_NAVIGATECOMPLETE2`, `DISPID_DOCUMENTCOMPLETE`, `DISPID_NAVIGATEERROR`, `DISPID_ONQUIT`.
- BeforeNavigate2: top-level-only filter (`IsTopLevelFrame`), uses existing `NavigationRouter` decision, sends via existing `BhoIpcBridge` only when present; **cancels IE navigation only when router returns CancelAndRouteToCef AND IPC send succeeds**. No second router.

## Not proven
- Genuine IE load/SetSite/Advise/BeforeNavigate2 runtime not proven (no authorized registry-writing runtime test run).
- Build/test status: see AUTOMATED_TEST_RESULTS.md / CI run.

## Gaps / next
- Full per-tab isolation relies on IE creating per-tab BHO instances (normal model) but not runtime-verified.
- Add instrumentation/log pickup in runtime test workflow when authorized.
