# Phase 7.3C.2 Runtime Report

**Date:** 2026-12-23  
**Branch:** `phase73c2-ie-runtime-activation`  
**Status:** **BLOCKED / NOT EXECUTED** (no explicit per-test HKCU registry-write authorization)

## What was done (safe, no registry writes)
- Inspected COM DLL source/utility: `ComModule.cpp/h`, `ClassFactory.h`, `BhoComServer.cpp`, `DocObjectComServer.cpp`, `Phase73RegTest.cpp`, `Guids.h`.
- Verified registration code uses **HKEY_CURRENT_USER only** (no HKLM paths found in code). Cleanup deletes only the specific CLSID/BHO HKCU keys.
- Dry-run plan reviewed (see below) / collision check performed (read-only): target CLSIDs not present in HKCU/HKLM Classes or BHO keys.
- Verified CI-packaged DLLs exist (Phase 7.3C.1 artifacts, run 51295073207) with correct exports/arch.

## Dry-run plan (no writes performed)

### BHO (x64 example DLL path placeholder)
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (default) = `IE Reborn BHO (Phase73 prototype)`
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}\InprocServer32` (default) = `<explicit DLL path>`
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}\InprocServer32` `ThreadingModel` = `Apartment`
- `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (default) = `IE Reborn BHO (Phase73 prototype)`

### DocObject
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000002}` (default) = `IE Reborn DocObject (Phase73 prototype)`
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000002}\InprocServer32` (default) = `<explicit DLL path>`
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000002}\InprocServer32` `ThreadingModel` = `Apartment`

## Collision check (read-only)
Both CLSIDs absent in HKCU/HKLM `Software\Classes\CLSID`, WOW6432Node CLSID, and Browser Helper Objects keys. **No collisions found.**

## Why runtime activation not executed
- Explicit per-test authorization to write HKCU registry was **not given**.
- `Phase73RegTest.exe` not available locally (CI built DLL/lib artifacts; exe not downloaded). Even if available, apply mode would not be run without authorization.
- Phase rule: "If authorization is absent, stop before registry writes and report the exact blocker."

## What would be required (explicit authorization)
1. User confirms exact DLL paths (per-user location, e.g. `%LOCALAPPDATA%\IE-Reborn\bin\x64\...`).
2. User explicitly authorizes HKCU-only `apply` for BHO test.
3. Run utility plan -> apply (typed YES) -> launch genuine IE -> capture logs/HRESULTs -> close IE -> cleanup -> verify removal.
4. Only after BHO cleanup verified, authorize DocObject test separately.

## Result
- BHO runtime activation: **BLOCKED / NOT EXECUTED**
- DocObject runtime activation: **BLOCKED / NOT EXECUTED**
- Cleanup verification: **NOT EXECUTED** (no writes)
- Build/exports/Python tests: PASS (prior evidence)