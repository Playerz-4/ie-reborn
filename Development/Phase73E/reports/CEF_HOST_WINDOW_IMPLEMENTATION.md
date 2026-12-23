# CEF Host Window Implementation (Phase 7.3E.4)

**Date:** 2026-12-23

## Components

- `src/host/BrowserHostWindow.h/.cpp` — real Win32 host window (`CreateWindowExW`, show/hide/focus/bounds/client rect/destroy, resize/focus callbacks via `GWLP_USERDATA`).
- `src/host/BrowserHostLayout.h/.cpp` — computes browser bounds from host client rect (clamped >=0).
- `src/host/BrowserHostController.h/.cpp` — binds host window + browser manager + browser instance; attaches browser as child HWND, applies layout/resize, visibility, focus forwarding, close/cleanup.

## Behavior

- Real parent HWND created by Win32 API (not fake handle).
- CEF browser created as child (`CefWindowInfo::SetAsChild`) with parent HWND.
- On host resize/focus callbacks, controller resizes browser HWND (`SetWindowPos`) and calls `CefBrowserHost::WasResized()`.
- Cleanup closes browser instance before/with host destruction; manager waits for all-closed before CEF shutdown.

## Scope

No IE integration, no tabs UI, no navigation controls, no registry changes.
