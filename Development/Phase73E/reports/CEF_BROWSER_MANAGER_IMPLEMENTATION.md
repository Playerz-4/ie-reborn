# CEF Browser Manager Implementation (Phase 7.3E.3)

**Date:** 2026-12-23

## Files

- `src/browser/CefBrowserManager.h/.cpp` — manager (create/track/close/close-all)
- `src/browser/CefBrowserInstance.h/.cpp` — instance state + snapshot
- `src/browser/CefBrowserClient.h/.cpp` — CEF client/handlers
- `src/host/BrowserSmokeTest.h/.cpp` — real smoke test (host HWND, controlled page)
- `tests/browser_manager_tests.cpp` — guard/state unit tests

## Manager responsibilities

- Rejects creation before CEF init, while shutting down, with empty URL, or invalid parent HWND.
- Assigns unique instance IDs (`next_instance_id_`), stores instances, prevents duplicate registration.
- Creates real CEF browser via `CefBrowserHost::CreateBrowser` with `CefWindowInfo::SetAsChild` (real HWND) and `CefBrowserClient`.
- Tracks instances by ID; supports lookup, close-by-id, close-all.
- Rejects unknown close IDs and invalid lifecycle transitions.
- Does not call CEF shutdown (caller owns lifecycle); `CloseAllBrowsers()` requests close and caller waits for all-closed before shutdown.

## Scope

- No IE BHO/ActiveX integration. No tabs UI. No external navigation. No extensions/profiles.
