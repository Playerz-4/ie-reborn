# Phase 7.3C.1 Implementation Report

**Date:** 2026-12-23  
**Branch:** `phase73c1-com-packaging` (repo `Playerz-4/ie-reborn`)  
**Scope:** COM DLL packaging + export verification + reversible HKCU registration utility (source).  
**No registry writes performed. No HKLM. No admin. No Vega. No Original/C2/C3 modified.**

## What was implemented
- COM server infrastructure (shared by BHO/DocObject):
  - `src/common/Guids.h` (prototype CLSIDs)
  - `src/common/ComModule.h/.cpp` (module refcount, HKCU-only register/unregister helpers)
  - `src/common/ClassFactory.h` (generic `IClassFactory` with lock/refcount)
- BHO COM DLL server: `src/bho/BhoComServer.cpp` + `RebornBHO.def` (`DllMain`, `DllCanUnloadNow`, `DllGetClassObject`, `DllRegisterServer`, `DllUnregisterServer`)
- DocObject COM DLL server: `src/activex/DocObjectComServer.cpp` + `RebornDocObject.def` (same exports)
- CMake updated to build `RebornBHO`/`RebornDocObject` as SHARED DLLs (x86/x64) and `Phase73RegTest` utility.
- Reversible HKCU-only registration test utility: `src/tools/Phase73RegTest.cpp` (plan/apply/cleanup; explicit `YES` confirmation; logs actions; HKCU only; no auto-run).
- CI workflow updated to build DLLs and verify exports with `dumpbin` (no registration).

## Build / export verification (GitHub Actions)
Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51295073207 (PASS, x86+x64)

| Arch | DLL | Size (bytes) | SHA256 | Exports verified |
|---|---|---:|---|---|
| x64 | `RebornBHO.dll` | 70144 | `83FD4C4D8DF9DB084CC675D2A67C63575E290E71F3EECA600E36CC62262528A3` | DllCanUnloadNow/GetClassObject/RegisterServer/UnregisterServer |
| x64 | `RebornDocObject.dll` | 25088 | `E984A9EEFD43E72B0CAC3B332C151E0488FBF029274744BF489CDC3EFA0481B1` | DllCanUnloadNow/GetClassObject/RegisterServer/UnregisterServer |
| x86 | `RebornBHO.dll` | 61440 | `A5225193FCE839DEF2C4DB6102D2FD98AF529BB7434A7A7B698C44592219CBA8` | DllCanUnloadNow/GetClassObject/RegisterServer/UnregisterServer |
| x86 | `RebornDocObject.dll` | 20480 | `5F86815D682F8EAF59179A58EC7B7564EB4EBBCF903F1465CF23E632FD7F145D` | DllCanUnloadNow/GetClassObject/RegisterServer/UnregisterServer |

Machine types confirmed by dumpbin: x64=`8664`, x86=`14C`.

## Tests
- Python: `py -3 -m unittest tests.test_router tests.test_tickets tests.test_bridge_messages` => **19 PASS**.
- C++ compile/export check: **PASS** (CI). No COM activation/runtime tests.

## Runtime activation (genuine IE)
- **NOT EXECUTED / UNVERIFIED.** No HKCU registration was performed (explicit per-test authorization not given in this session). Utility exists but was not run.
- Genuine IE COM/IEFrame availability was previously observed on this machine (Phase 7.3C), but activation proof for these DLLs was not obtained.

## Status
- BHO/DocObject COM DLL packaging: **IMPLEMENTED/BUILT/EXPORT-VERIFIED (compile)**
- Class factories/refcount/module lifetime: **IMPLEMENTED/COMPILE-VERIFIED**
- HKCU registration/cleanup utility: **IMPLEMENTED (source), NOT RUN**
- Genuine IE activation: **BLOCKED/UNVERIFIED** (no authorized HKCU registration test executed)