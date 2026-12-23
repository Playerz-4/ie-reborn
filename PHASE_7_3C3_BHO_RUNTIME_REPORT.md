# Phase 7.3C.3 BHO Runtime Report

**Status:** PREPARED — AWAITING USER AUTHORIZATION (no registry writes performed)

## Completed (safe)
- Branch: `phase73c3-bho-runtime`.
- BHO DLLs verified (CI 51295073207): x86/x64 exports+arch OK.
- x86 BHO DLL copied to `%LOCALAPPDATA%\IE-Reborn\bin\x86\RebornBHO.dll` (SHA256 `A5225193FCE839DEF2C4DB6102D2FD98AF529BB7434A7A7B698C44592219CBA8`, 61440 bytes) — matches.
- Phase73RegTest.exe (x86, CI 51298984268) copied to `%LOCALAPPDATA%\IE-Reborn\bin\x86\Phase73RegTest.exe` (SHA256 `5798A4519D2D17DCF09602E2682807FF35FE06294B3377D8C2D746D050B23F92`, 48128 bytes).
- Source inspected: HKCU-only writes, no HKLM, no admin, explicit YES confirmation, cleanup limited to own keys.
- Collision check (read-only): CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` absent in HKCU/HKLM CLSID/WOW6432Node/BHO.
- Genuine IE process mix observed: 64-bit frame (pid 15340) + 32-bit tab processes.
- Dry-run plan documented (see `BHO_REGISTRATION_DRY_RUN_REPORT.md`). Utility plan execution blocked by local policy (Access denied on unsigned exe); no registry writes occurred.

## Exact proposed HKCU entries (BHO only) — NOT APPLIED
1. `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (default) = `IE Reborn BHO (Phase73 prototype)`
2. `...\InprocServer32` (default) = `C:\Users\stum2017014310\AppData\Local\IE-Reborn\bin\x86\RebornBHO.dll`
3. `...\InprocServer32` `ThreadingModel` = `Apartment`
4. `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (default) = `IE Reborn BHO (Phase73 prototype)`

Cleanup would remove only keys 4,1,2 (the specific CLSID/BHO keys). No HKLM.

## Not performed (awaiting explicit authorization)
- HKCU apply
- IE BHO load/SetSite/DWebBrowserEvents2/BeforeNavigate2 runtime test
- Cleanup execution

## Blockers
- Explicit user authorization required before any registry write.
- Utility exe blocked by local policy; if authorized, apply may need an equivalent manual HKCU write using only the reviewed values (still requires explicit authorization) or an allowed execution path.
