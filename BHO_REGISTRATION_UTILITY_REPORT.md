# BHO Registration Utility Report (Phase 7.3C.3)

## Source inspected
- `Development/Phase73/src/tools/Phase73RegTest.cpp`
- `Development/Phase73/src/common/ComModule.h/.cpp`
- `Development/Phase73/src/common/Guids.h`

## Behavior (code-reviewed)
- Commands: `plan`, `apply`, `cleanup`.
- `apply`/`cleanup` require explicit typed confirmation (`YES`).
- Writes only HKCU (`HKEY_CURRENT_USER`) via `RegCreateKeyExW(HKEY_CURRENT_USER, ...)` / `RegSetValueExW`; **no HKLM**.
- Registers only provided CLSID (BHO: `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`) and, for BHO, the HKCU Browser Helper Objects key.
- Sets `ThreadingModel=Apartment`.
- Cleanup deletes only the specific CLSID/InprocServer32 and BHO keys (RegDeleteTreeW on those paths).
- No admin elevation. No machine-wide install. No auto-run.

## Build status
- CI build PASS (run 51298984268, x86+x64). x86 exe artifact downloaded:
  - `%LOCALAPPDATA%\IE-Reborn\bin\x86\Phase73RegTest.exe` (copied from CI artifact)
  - Size: 48128 bytes
  - SHA256: `5798A4519D2D17DCF09602E2682807FF35FE06294B3377D8C2D746D050B23F92`
  - Intended arch: x86 (built in x86 matrix)

## Execution
- Plan/dry-run execution on this machine: **BLOCKED** (`Access is denied` when launching downloaded unsigned exe; local policy/AV). No registry writes performed.
- Plan was verified by source inspection instead (see dry-run report).