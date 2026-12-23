# ActiveX DocObject Source Report (Phase 7.3A)

**Status:** PARTIALLY IMPLEMENTED (source-only skeleton). **NOT BUILT. NOT REGISTERED. NOT ACTIVATED.**

## Files
- `Development/Phase73/src/activex/RebornDocObject.h`
- `Development/Phase73/src/activex/RebornDocObject.cpp`

## Implemented interfaces (skeleton)
- `IOleObject` (SetClientSite/GetClientSite/Close/DoVerb/SetHostNames/SetMoniker/GetUserClassID basic handling)
- `IOleInPlaceObject` / `IOleWindow` (GetWindow, InPlaceDeactivate, SetObjectRects)
- `IOleInPlaceActiveObject` (minimal stubs)
- `IOleCommandTarget` (QueryStatus stub, Exec placeholder)
- `IObjectWithSite` (SetSite/GetSite)

## Implemented behavior
- COM refcounting / QI.
- Client site/in-place site storage.
- Basic activation path in `DoVerb` (creates child host window, activates UI).
- Resize via `SetObjectRects`.
- Cleanup in `Close`/destructor.

## Placeholders / incomplete
- Real CLSID/ProgID/MIME registration metadata (HKCU test plan only; no registration).
- `IOleDocument`/`IOleDocumentView` support (may be required depending on IE activation path).
- Persistence/moniker URL loading (`IPersistMoniker`/`IPersistStreamInit`) for real navigation.
- Vega surface hosting inside child HWND.
- Command mapping (`Browse/Back/Forward/Refresh/Stop`) to bridge.
- Full DocObject/MIME filter requirements investigation on real IE.
- Build + real activation tests.