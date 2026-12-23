# BHO Registration Requirements (Phase 7.5.1)

**Date:** 2026-12-23
**Status:** DOCUMENTED ONLY — NOT PERFORMED (no HKCU/HKLM writes authorized)

## Required per-user (HKCU) registration (x86 IE/BHO target)

CLSID key:
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`
- `InprocServer32` default = path to x86 `Phase75BhoSkeleton.dll` (or final ReB0rn BHO DLL)
- `InprocServer32\ThreadingModel = Apartment`

BHO discovery key:
- `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`

## x64 considerations

- Separate x64 DLL and matching bitness registration would be required for x64 IE host scenarios.
- HKCU WOW64/Classes behavior must be verified explicitly before any test (no assumption).

## Safety/authorization

- No HKLM writes.
- No HKCU writes performed.
- No registration script executed.
- Live BHO activation requires separate explicit user authorization for HKCU registration and separate cleanup verification.
