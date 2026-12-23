# BHO Source Report (Phase 7.3A)

**Status:** PARTIALLY IMPLEMENTED (source-only skeleton). **NOT BUILT. NOT REGISTERED. NOT TESTED in IE.**

## Files
- `Development/Phase73/src/bho/RebornBHO.h`
- `Development/Phase73/src/bho/RebornBHO.cpp`

## Implemented
- `RebornBHO` COM object with `IUnknown` refcounting (`AddRef/Release`).
- `IObjectWithSite::SetSite/GetSite` (stores site, triggers connect/disconnect).
- `Connect()`: queries `IWebBrowser2`, finds `DIID_DWebBrowserEvents2` connection point, `Advise()`.
- `Disconnect()`: `Unadvise()`, releases connection point/browser/site safely.
- `IDispatch::Invoke` handles `DISPID_BEFORENAVIGATE2` and extracts URL/cancel args.
- `HandleBeforeNavigate2()` parses URL (VT_BSTR / VT_BYREF|VT_VARIANT).

## Incomplete / TODO
- Actual tab identification (frame HWND/TabWindowClass association).
- Call NavigationRouter + issue NavigationTicket + forward to DocObject/VegaHost bridge.
- Set `Cancel=VARIANT_TRUE` only for supported routed navigations (after wiring).
- Top-level frame filtering (`pDisp == browser_`), redirect/popup/new-tab handling.
- Error/completion events (`NavigateComplete2`, `DocumentComplete`, `NavigateError`, `NewWindow3`).
- Per-user registration metadata (HKCU-only) — **not created/applied**.
- Build verification (MSVC) and real IE load test.

## Constraints respected
- No registration performed.
- No HKLM/admin.
- No injection/system modification.