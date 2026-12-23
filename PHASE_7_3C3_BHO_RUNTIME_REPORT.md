# Phase 7.3C.3 BHO Runtime Report

**Status:** BLOCKED / NOT EXECUTED (stopped at mandatory dry-run authorization checkpoint)

## Completed (safe)
- Branch created: `phase73c3-bho-runtime`.
- BHO DLLs inspected/verified (hash/export/arch/CLSID). Files copied to `%LOCALAPPDATA%\IE-Reborn\bin\x64|x86\RebornBHO.dll` (hash match).
- Genuine IE observed running (IEFrame/COM available in Phase 7.3C). Current processes: 64-bit frame (15340) + 32-bit tab processes.
- No registry writes performed.

## Dry-run registration plan (BHO only)

**No apply performed. Explicit user authorization required before any registry write.**

Target CLSID: `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (no HKCU/HKLM collision found).

Proposed HKCU keys/values (for selected DLL path):
1. `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (default) = `IE Reborn BHO (Phase73 prototype)`
2. `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}\InprocServer32` (default) = `<selected DLL path>`
3. `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}\InprocServer32` `ThreadingModel` = `Apartment`
4. `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (default) = `IE Reborn BHO (Phase73 prototype)`

Cleanup (only these keys): delete InprocServer32 key, CLSID key, BHO key under HKCU.

## Safety checks
- HKCU only: YES (code-reviewed). No HKLM. No admin. No machine-wide. No Protected Mode bypass.
- Existing collisions: none found.
- Unrelated entries preserved: cleanup targets only the listed CLSID/BHO keys.
- Phase73RegTest.exe not available locally (only DLL/lib artifacts downloaded); plan above matches utility `plan` output logic.

## Blockers
- **Explicit per-test authorization not provided** (required before apply).
- Process bitness is mixed (64-bit frame, 32-bit tabs). Must choose correct arch/registry view; wrong arch will fail to load.
- No local Phase73RegTest.exe artifact downloaded; execution would need the built utility or an authorized manual equivalent.

## Result
- DLL verification: PASS
- Registration apply: NOT EXECUTED
- BHO load/SetSite/DWebBrowserEvents2/BeforeNavigate2: NOT EXECUTED
- Cleanup: NOT EXECUTED (no apply)