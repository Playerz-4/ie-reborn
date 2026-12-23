# BHO Implementation Audit (Phase 7.5.1)

**Date:** 2026-12-23
**Branch:** `phase75-ie-integration`
**Audited baseline:** `622838e` (Phase 7.5 skeleton) + 7.5.1 fixes

## Findings

| Item | Baseline (622838e) | 7.5.1 status |
|---|---|---|
| COM class (`RebornBHO`) | Present | Present |
| `IUnknown` (QI/AddRef/Release) | Present | Present |
| `IObjectWithSite` SetSite/GetSite | Present | Present |
| `IOleCommandTarget` | Present | Present |
| Reference counting | Present | Present (Interlocked) |
| Object lifetime/Detach | Present | Present (site/browser released) |
| Class factory (`IClassFactory`) | Missing | Added (`ClassFactory.*`) |
| DLL exports (`DllGetClassObject`/`DllCanUnloadNow`/`DllMain`) | Missing | Added (`BhoExports.cpp` + .def) |
| CLSID definition | Missing | Added (`BhoCom.h`, `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`, not registered) |
| Server lock/object counts | Missing | Added (`g_server_locks/g_server_objects`) |
| DWebBrowserEvents2 sink / BeforeNavigate2 wiring | Missing | **Still missing** |
| Browser/navigation event handling | Missing | **Still missing** |
| IE process/instance identity / IPC | Missing | **Still missing** |
| Registration | Not performed | Not performed (no authorization) |

## Safe fixes applied (no registry/activation)

- Added class factory and DLL COM exports/DEF.
- Added CLSID constant (documentation/future authorized registration only).
- Added server lock/object tracking.
- Extended unit tests for QI/class factory/create-instance/lock server.

## Not claimed

- BHO is not proven to load inside genuine IE.
- No live navigation interception evidence.
