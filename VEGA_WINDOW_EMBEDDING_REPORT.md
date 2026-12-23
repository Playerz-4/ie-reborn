# Vega Window Embedding Contract (Phase 7.3D.6)

**Status: SOURCE-ONLY / UNVERIFIED (contract defined; NO actual IE embedding claimed)**

## Implemented (`Development/Phase73/src/activex/HostWindowContract.h`)
- `HostWindowContract`: `parent` HWND (provided by IE/DocObject site), `child` HWND (renderer-owned surface, when available), `bounds` RECT.
- `is_valid_parent(HWND)`: `IsWindow` check.
- `apply_bounds(HWND child, RECT)`: guarded `MoveWindow` on resize notifications.
- `detach_child(HWND& child)`: hide + `SetParent(nullptr)` + clear on close/destruction.

## Contract items documented
- Parent HWND contract: supplied by ActiveX DocObject site (`IOleInPlaceSite::GetWindow` / `DoVerb` `hwndParent`).
- Child window lifecycle: renderer owns child surface until shutdown; host detaches on close.
- Resize notifications: `SetObjectRects` -> `apply_bounds`.
- Focus/keyboard routing: TODO (`IOleInPlaceActiveObject::TranslateAccelerator` currently `S_FALSE`); not implemented.
- Close/destruction: `Close()` / `InPlaceDeactivate()` / `detach_child` TODO wiring.

## Verification status
- Header-only contract; compiled as part of source review only, not yet referenced by DocObject or renderer.
- **No genuine IE embedding** — Phase 7.3C BHO/DocObject activation remains BLOCKED by IT-managed Defender ASR policy; no Vega child window has ever been created.
