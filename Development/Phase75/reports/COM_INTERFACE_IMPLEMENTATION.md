# COM Interface Implementation (Phase 7.5)

**Date:** 2026-12-23

## Implemented

- RebornBHO: IUnknown / IObjectWithSite / IOleCommandTarget (skeleton).

## Not implemented

- Full BHO event sink (DWebBrowserEvents2) wiring.
- ActiveX DocObject COM interfaces (IOleObject/IOleInPlaceObject/IOleInPlaceActiveObject/etc.) — not implemented.
- Class factory / registry-free manifest activation.

## Status

COM skeleton compiles and unit-tested for basic QI/refcount/site. No activation.
