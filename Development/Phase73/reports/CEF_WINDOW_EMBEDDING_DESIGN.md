# CEF Window Embedding Design (Phase 7.3D.3)

**Date:** 2026-12-23  
**Status:** DESIGN ONLY

## 1. HWND contract

- **Parent HWND**: owned/provided by IE ActiveX DocObject site (`IOleInPlaceSite::GetWindow` in real activation). Stored as `HostWindowContract.parent`.
- **Child HWND**: CEF browser window created as child of parent. Stored as `HostWindowContract.child`.
- `HostWindowContract` (existing) provides `is_valid_parent`, `apply_bounds`, `detach_child`.

## 2. Embedding flow

1. DocObject receives in-place activation / site window.
2. Host validates parent HWND.
3. CEF browser is created with `CefWindowInfo::SetAsChild(parent, bounds)` (or equivalent CEF API at implementation time).
4. Host stores child HWND after creation.
5. On resize/focus/show commands from DocObject, host applies bounds/focus.

## 3. Resize handling

- Source: ActiveX `SetObjectRects` / container resize notifications.
- Host computes client rect and calls `apply_bounds(child, rect)`.
- CEF/browser host is notified by normal Win32 child resizing; no DPI-unaware assumptions.
- Minimum size clamp can be applied to avoid negative/zero dimensions.

## 4. Focus and keyboard forwarding

- On activation: focus child browser HWND (`SetFocus`/CEF focus API as appropriate).
- Tab/accelerator keys: DocObject `IOleInPlaceActiveObject::TranslateAccelerator` must forward relevant keys to CEF/host. (Currently TODO in reports; design required in implementation.)
- Avoid focus loops between IE frame and CEF child.

## 5. Destruction / cleanup

- On tab close/navigation away/deactivation:
  - Close browser.
  - `detach_child()` hides and detaches child HWND.
  - Release references after `OnBeforeClose`.
- On parent destruction, child must be detached/closed first to prevent orphan HWND.
- `VegaHost::shutdown_all()` handles all tabs.

## 6. C2 reference and delta

- C2 uses external owned overlay (`SetWindowPos`/owner window) because no in-process DocObject. This is proven for C2 only.
- Phase 7.3E DocObject embedding differs: child HWND inside DocObject site (preferred for genuine IE hosting). That path remains **UNVERIFIED** on Win11 until C.3/DocObject activation is proven.

## 7. Risks

- IE Protected Mode / UIPI / cross-IL constraints may affect embedding (UNRESOLVED).
- ActiveX in-place activation sequence can be fragile on retired IE Win11 surface.
- Focus/accelerator handling is a common failure point; needs runtime tests.
