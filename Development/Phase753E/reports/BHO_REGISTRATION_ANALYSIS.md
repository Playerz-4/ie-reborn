# BHO Registration Analysis (Phase 7.5.3E)

## Current BHO artifact
- Target: `Phase75BhoSkeleton` (CMake: `Development/Phase75/CMakeLists.txt`, SHARED DLL, links Phase75IpcCore).
- Source: `Development/Phase75/src/bho/*` (RebornBHO, RebornEventSink, ClassFactory, BhoExports, DEF).
- CLSID: `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (`BhoCom.h`).
- Exports (confirmed in CI-built DLL artifacts): `DllGetClassObject`, `DllCanUnloadNow`, `DllMain`. No `DllRegisterServer`/`DllUnregisterServer`.

## Required COM configuration (HKCU per-user, matching bitness)
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (default) = `IE Reborn BHO (Phase 7.5)`
- `HKCU\Software\Classes\CLSID\{...}\InprocServer32` (default) = absolute path to matching-bitness `Phase75BhoSkeleton.dll`
- `HKCU\Software\Classes\CLSID\{...}\InprocServer32\ThreadingModel` = `Apartment`
- `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (default) = `IE Reborn BHO` (or NoExplorer policy not set)

## Bitness / registry view
- x64 IE (`C:\Program Files\Internet Explorer\iexplore.exe`) needs x64 DLL and 64-bit registry view.
- x86 IE (`C:\Program Files (x86)\Internet Explorer\iexplore.exe`) needs x86 DLL and 32-bit registry view.
- On 64-bit Windows, HKCU\Software\Classes is reflected/merged; for 32-bit COM registration the effective path is `HKCU\Software\Classes\WOW6432Node\CLSID\...` (32-bit view). Do not blindly duplicate; write the correct view for the target architecture.

## Blocker
- CLSID not registered (read-only check). `CoCreateInstance` actual result: `0x80040154 REGDB_E_CLASSNOTREG`.
- No registry writes performed. Explicit authorization required.
