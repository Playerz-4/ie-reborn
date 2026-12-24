# ActiveX DocObject Implementation (Phase 7.5.3H)

## Status
- NOT IMPLEMENTED as a runtime-proven DocObject in this turn. No fake DocObject.
- This report defines the required real implementation contract.

## Required separate identity
- Separate CLSID from BHO (`{D7A4B8C1-6D31-4F2A-9E55-100000000001}` remains BHO only).
- Proposed ReB0rn DocObject CLSID (new, reserved for implementation): to be declared in code as `CLSID_RebornDocObject` (explicit constant; not reused for BHO).

## Required interfaces (real behavior)
- `IOleObject`: SetClientSite/GetClientSite, SetHostNames, Close, SetMoniker/GetMoniker, InitFromData/GetClipboardData, DoVerb, EnumVerbs, Update, IsUpToDate, GetUserClassID, GetUserType, SetExtent/GetExtent, Advise/Unadvise/EnumAdvise, GetMiscStatus, SetColorScheme.
- `IOleDocument` / `IOleDocumentView`: CreateView/EnumViews/GetDocMiscStatus; SetInPlaceSite/GetInPlaceSite/GetDocument/SetRect/GetRect/Show/UIActivate/Open/CloseView/SaveViewState/ApplyViewState/Clone as applicable.
- `IOleInPlaceObject` / `IOleInPlaceActiveObject`: in-place activation/deactivation, window/rect management, TranslateAccelerator, frame/UI activation.
- `IOleCommandTarget`: query/exec for host commands.
- `IServiceProvider`: service delegation only where justified.
- `IObjectSafety`: return actual supported safety options based on real behavior (no blanket safe-for-scripting/init unless justified).
- Persistence as required by host activation path (IPersistStreamInit/IPersistStorage/IPersistMoniker) — implement only real supported semantics.

## Hosting requirement
- Create real child HWND for document view when in-place activated.
- Handle sizing/focus/show/hide.
- Connect hosted content to existing sandboxed CEF 156 host via existing authenticated IPC/navigation bridge (no second navigation system).
- Clean teardown: deactivate, destroy window, release site/advise sinks, break cycles.

## Evidence required before claiming done
- Genuine IE activates DocObject CLSID.
- In-place site calls observed; view window created.
- Content renders via existing CEF 156 host (sandbox ON).
- x86/x64 validated separately.
