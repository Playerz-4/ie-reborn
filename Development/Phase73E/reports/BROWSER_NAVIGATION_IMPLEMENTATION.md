# Browser Navigation Implementation (Phase 7.3E.5)

**Date:** 2026-12-23

## Components

- `src/navigation/NavigationState.h` — navigation state snapshot (URL, title, loading, can_go_back/forward, last_error).
- `src/navigation/BrowserNavigationController.h/.cpp` — real CEF navigation commands by browser instance ID.
- `src/browser/CefBrowserInstance.*` — extended with `is_loading/can_go_back/can_go_forward/current_url/navigation_error` and `OnLoadingStateChange`.
- `src/browser/CefBrowserClient.*` — forwards `OnLoadingStateChange`; treats `ERR_ABORTED` as intentional stop/cancel (no spurious error).
- `src/browser/CefBrowserManager.*` — exposes `IsShuttingDown()` guard.

## Real CEF APIs used

- `CefFrame::LoadURL`
- `CefBrowser::GoBack` / `CanGoBack`
- `CefBrowser::GoForward` / `CanGoForward`
- `CefBrowser::Reload` / `ReloadIgnoreCache`
- `CefBrowser::StopLoad`
- `CefBrowser::GetMainFrame`

No fake navigation/history.

## Validation/guards

- Rejects empty/malformed/unsupported schemes (supports http/https/file; rejects control chars/spaces/missing payload).
- Rejects unknown browser ID, missing manager, shutting down, closed/closing/error instance, missing browser/frame.
- Invalid URL sets navigation error on instance and returns failure.
