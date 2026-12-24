# BHO Correct Artifact Audit (Phase 7.5.3G)

## Candidate
- `Phase75BhoSkeleton.dll` (only BHO DLL target in `Development/Phase75/CMakeLists.txt`).

## Source evidence (actual)
- `BhoExports.cpp`: exports `DllMain`, `DllGetClassObject` (CLSID_RebornBHO), `DllCanUnloadNow`.
- `ClassFactory.cpp`: creates `RebornBHO()`, supports IClassFactory, no aggregation.
- `RebornBHO.h/.cpp`: implements `IObjectWithSite`, `IOleCommandTarget` (stub), `IDispatch`; stores site/browser; finds `DIID_DWebBrowserEvents2` connection point; `Advise`/`Unadvise`; handles `DISPID_BEFORENAVIGATE2=250`; extracts URL/frame/top-level; routes via existing `NavigationRouter`/tickets; sends via `BhoIpcBridge` (authenticated IPC) when configured; has bootstrap-based `EnsureIpcBridgeLocked()` helper (not auto-invoked from SetSite in current stable code).
- `RebornEventSink`: separate COM sink (no ref cycle), detaches owner safely.
- `BhoCom.h`: CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`.

## Artifact evidence (actual, CI run 51602007484)
- x64 DLL: PE 0x8664, exports DllGetClassObject/DllCanUnloadNow/DllMain.
- x86 DLL: PE 0x014C, same exports.
- No DllRegisterServer.

## Naming note
- "Skeleton" is legacy target name; code contains the current ReB0rn BHO implementation (not a stub-only artifact). This is the correct artifact to test.

## Risks
- Built with /MD (VC runtime dependency) — present on VS-enabled windows-2022 runner.
- No self-registration; manual HKCU registration required.
- Genuine IE loading still unproven.
