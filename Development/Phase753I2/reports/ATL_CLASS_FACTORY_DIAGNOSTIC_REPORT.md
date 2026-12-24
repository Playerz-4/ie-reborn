# Phase 7.5.3I.2 ATL Class Factory Diagnostic Report

## Status
**ROOT CAUSE IDENTIFIED AND FIXED (registry-independent).** Direct class-factory path now succeeds. Genuine IE activation is still NOT proven (no activation experiment run).

## 1. Exact root cause
`Development/Phase75/src/atl/AtlModule.cpp` registered ATL classes with the old ATL3-style named object map:

- `BEGIN_OBJECT_MAP(ObjectMap)`
- `OBJECT_ENTRY(...)`
- `END_OBJECT_MAP()`

but the module is `ATL::CAtlDllModuleT<RebornAtlModule>` (ATL7+ pattern) and exported `DllGetClassObject` via `g_atlModule.DllGetClassObject(...)`. `CAtlDllModuleT` resolves class factories from the ATL auto object map (`OBJECT_ENTRY_AUTO` / ATL object-map section). The named `ObjectMap` array was never connected to the module, so the effective object map was empty.

Result: `DllGetClassObject` returned `CLASS_E_CLASSNOTAVAILABLE (0x80040111)` for the valid BHO CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`. This is a source/configuration defect (ATL object-map wiring), not a registry/IE/permission issue.

## 2. Relevant source files/functions
- `Development/Phase75/src/atl/AtlModule.cpp` (root cause + fix): `RebornAtlModule`, `g_atlModule`, `DllMain`, `DllCanUnloadNow`, `DllGetClassObject`, `DllRegisterServer`, `DllUnregisterServer`, object map registration.
- `Development/Phase75/src/atl/AtlBho.h/.cpp`: `RebornAtlBho` (CLSID `{...0001}`, `CComCoClass`, `DECLARE_NO_REGISTRY`, `IObjectWithSite`/IDispatch COM map) - no change.
- `Development/Phase75/src/atl/AtlDocObject.h/.cpp`: `RebornDocObject` (`{...0002}`) - no change.
- `Development/Phase75/src/atl/AtlIds.h`: CLSIDs preserved.
- `Development/Phase75/src/atl/Phase75AtlIeIntegration.def`: exports unchanged.
- `Development/Phase75/CMakeLists.txt`: added diagnostic exe target.
- `Development/Phase75/tests/atl_class_factory_diag.cpp`: new registry-independent diagnostic.

## 3. Before / after HRESULT results
### Before (Phase 7.5.3I.1, run 51659273340, commit `9b3345d`)
- DLL SHA256: `8BBEEBF715C904AD7711074091C71F17DB9BE36845A3D71BDE6C2B3FE6E42F98` (x64, 0x8664)
- In-process COM activation (`CoCreateInstance`, after temp HKCU registration): `COCREATE_HRESULT=0x80040111` (`CLASS_E_CLASSNOTAVAILABLE`)
- No instance created; `IObjectWithSite` QI not reached.
- IE module load / SetSite / Advise / BeforeNavigate2: no evidence.

### After (Phase 7.5.3I.2, run 51666437772, commit `1a9a178`, registry-independent)
- DLL SHA256: `59BE6D26B145F41B8832B713A8E3193E2F95D7E62CA27573769E2F94D0F48E8E` (x64, 0x8664)
- Exports present: DllGetClassObject/DllCanUnloadNow/DllRegisterServer/DllUnregisterServer = true
- Diagnostic (`Phase75AtlClassFactoryDiag.exe`, direct LoadLibrary/GetProcAddress/DllGetClassObject, **no CoCreateInstance, no registry**):
  - `CoInitializeEx=0x00000000`
  - `LOAD_LIBRARY=OK`
  - `GETPROC_DllGetClassObject=OK`
  - `CLSIDFromString=0x00000000`
  - `DllGetClassObject_UNKNOWN_CLSID=0x80040111` (expected rejection)
  - `DllGetClassObject_REQUESTED_CLSID=0x00000000`
  - `FACTORY=OK`
  - `CreateInstance_IUnknown=0x00000000`
  - `QI_IObjectWithSite=0x00000000`
  - `CLEANUP=OK`
  - Exit code 0

## 4. Diagnostic methodology
- Built on disposable GitHub Actions `windows-2022` runner (no registry writes).
- Native x64 diagnostic exe loaded the built DLL via `LoadLibraryW`, resolved `DllGetClassObject` via `GetProcAddress`, called it directly for an intentionally unknown CLSID and for the requested BHO CLSID (`{D7A4B8C1-6D31-4F2A-9E55-100000000001}`), requested `IClassFactory`, called `CreateInstance(IUnknown)`, queried `IObjectWithSite`, released interfaces, unloaded DLL.
- No `CoCreateInstance`. No HKCU/HKLM writes. No BHO registration/unregistration. No IE launch.

## 5. Build/test results
- Run 51661310663 (failed build): exposed macro token-pasting issue when `OBJECT_ENTRY_AUTO` was given fully-qualified namespaced class tokens (`__objMap_phase75` / `RebornAtlBho` redefinition errors).
- Fix: `using phase75::atl::RebornAtlBho; using phase75::atl::RebornDocObject;` then `OBJECT_ENTRY_AUTO(...)` with unqualified class names (commit `1a9a178`).
- Run 51666437772 (SUCCESS): build + diagnostic passed with results above.

## 6. DLL SHA256 / architecture
- Fixed DLL: `Phase75AtlIeIntegration.dll` SHA256 `59BE6D26B145F41B8832B713A8E3193E2F95D7E62CA27573769E2F94D0F48E8E`, Machine `0x8664` (x64).

## 7. Code changes / regression tests
- Code change (minimal): `AtlModule.cpp` switched from dead named object map to `OBJECT_ENTRY_AUTO` registrations for existing CLSIDs/classes.
- Regression/diagnostic test: `Development/Phase75/tests/atl_class_factory_diag.cpp` (registry-independent direct DllGetClassObject/class-factory test; includes unknown-CLSID negative check).
- No registry writes, no security-control changes, no CLSID/interface/IPC/sandbox changes.

## 8. Remaining limitations
- This proves the in-proc class-factory/object-map path only. It does **not** prove genuine IE11 BHO loading, `SetSite`, DWebBrowserEvents2 Advise, `BeforeNavigate2`, IPC to CEF host, or CEF rendering.
- x86 not tested at runtime (build-only comparison not executed in this run). No registration performed.
- The previous 7.5.3I.1 HKCU registration evidence was for the broken DLL (0x80040111). A new authorized activation experiment would be needed to test the fixed DLL.

## 9. Is another activation experiment justified?
**Yes, technically justified** (root cause fixed; registry-independent class factory now succeeds). But it still requires **separate explicit user authorization** for any HKCU/HKLM registration or genuine IE activation experiment. No such experiment was performed here.
