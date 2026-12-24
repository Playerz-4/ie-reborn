# ActiveX DocObject Implementation Report
- New clean-room DocObject: `Development/Phase75/src/atl/AtlDocObject.h/.cpp`, class `RebornDocObject`.
- Separate CLSID: `{D7A4B8C1-6D31-4F2A-9E55-100000000002}` (new, no repo collision; not BHO CLSID).
- Implemented interfaces (real, not fake-S_OK-only): IOleObject, IOleWindow, IOleInPlaceObjectWindowless/IOleInPlaceObject, IOleInPlaceActiveObject, IOleCommandTarget, IObjectWithSite, IObjectSafety, IPersist/IPersistStreamInit.
- Real behavior: creates real child HWND on in-place activation/DoVerb, handles SetClientSite, GetWindow, SetObjectRects (resize), OnDocWindowActivate focus, InPlaceDeactivate/Close destroy window, paints visible placeholder content.
- Not fully implemented: IOleDocument/IOleDocumentView/IHlinkTarget/IPersistMoniker/full CEF content hosting bridge. CEF coordination is not runtime-proven.
- Genuine IE activation/in-place hosting: NOT PROVEN.
