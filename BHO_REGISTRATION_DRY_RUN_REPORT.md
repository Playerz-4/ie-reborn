# BHO Registration Dry-Run Report (Phase 7.3C.3)

**Mode:** Source-verified dry run (utility `plan` logic). No `apply`/`cleanup` executed. **No registry writes.**

## Executable attempt
- Command attempted: `Phase73RegTest.exe plan bho C:\Users\stum2017014310\AppData\Local\IE-Reborn\bin\x86\RebornBHO.dll`
- Result: blocked by local policy (`Access is denied` launching unsigned CI exe). No registry access occurred.

## Exact planned entries (from utility code)
Target: BHO only, CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`

| # | Key (HKCU only) | Name | Value |
|---|---|---|---|
| 1 | `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` | (default) | `IE Reborn BHO (Phase73 prototype)` |
| 2 | `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}\InprocServer32` | (default) | `C:\Users\stum2017014310\AppData\Local\IE-Reborn\bin\x86\RebornBHO.dll` |
| 3 | `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}\InprocServer32` | `ThreadingModel` | `Apartment` |
| 4 | `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` | (default) | `IE Reborn BHO (Phase73 prototype)` |

## Cleanup scope (would remove only)
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}\InprocServer32`
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`
- `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`

## Verification
- No HKLM paths in code.
- No collision found for CLSID in HKCU/HKLM Classes/WOW6432Node/BHO (read-only check).
- DLL path exists; SHA256 matches verified value.
- IE process mix observed: 64-bit frame + 32-bit tabs (x86 DLL matches tab processes).