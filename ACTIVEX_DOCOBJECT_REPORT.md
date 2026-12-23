# ActiveX DocObject Report (Phase 7.3 Audit)

**Status:** Audit updated (owner authorized Jade-style architecture; **per-user only**). No DocObject implemented/registered/built.

## Target role
ReB0rn ActiveX DocObject hosts Vega inside IE's webpage area while preserving genuine IE chrome.

## Required interfaces (minimum investigation/prototype)
- `IOleObject`, `IOleInPlaceObject`/`IOleInPlaceActiveObject`
- `IOleDocument`/`IOleDocumentView` (DocObject hosting path)
- `IOleCommandTarget` (IE command routing)
- `IObjectWithSite` / site plumbing
- `IViewObject`/activation/drawing as required by IE
- `IPersist*`/moniker init as required for URL/document activation

## Per-user feasibility
| Item | HKCU/per-user | Status |
|---|---|---|
| CLSID/ProgID/InProcServer32 | `HKCU\Software\Classes` | UNVERIFIED in IE DocObject activation |
| DocObject category/MIME mapping | `HKCU\Software\Classes\MIME\Database\Content Type` / DocObject keys | UNVERIFIED |
| 32/64-bit bitness | must match IE host | UNVERIFIED |
| Protected Mode | no bypass | Possible blocker |
| Admin required | must be none | Only if HKCU works |

## Blockers
- Per-user DocObject activation in genuine IE is unproven.
- MIME/DocObject integration may depend on system components/policies.
- Windows 11 standalone IE unavailable.

## Allowed next step
Source-only DocObject skeleton + per-user HKCU registration test plan (no HKLM, no admin). Do not register on this machine without explicit per-test authorization.
