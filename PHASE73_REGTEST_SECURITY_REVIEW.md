# Phase73RegTest Security / Source Review

Scope: Development/Phase73/src/tools/Phase73RegTest.cpp, Development/Phase73/src/common/ComModule.cpp, Development/Phase73/src/common/ComModule.h, Development/Phase73/src/common/Guids.h, Development/Phase73/CMakeLists.txt.

## Findings (code-inspected)
- **HKCU only:** RegCreateKeyExW(HKEY_CURRENT_USER, ...) / RegSetValueExW used. No HKEY_LOCAL_MACHINE/HKLM references found in Phase73 tool/common code.
- **No elevation:** no manifest/UAC elevation, no shell-elevate APIs.
- **Scope:** registers only selected CLSID (BHO {D7A4B8C1-6D31-4F2A-9E55-100000000001} or DocObject {...0002} passed explicitly). BHO mode also writes only HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}.
- **Values:** InprocServer32 default = provided DLL path; ThreadingModel=Apartment; default name = label. No unrelated keys.
- **Dry-run (plan):** prints actions only; does not call registry write APIs.
- **Apply/cleanup safety:** pply/cleanup require interactive typed YES confirmation. Cleanup deletes only specific InprocServer32/CLSID/BHO keys via RegDeleteTreeW on those exact paths.
- **Architecture:** CMake builds same source for x86/x64 matrix; no arch-specific registry redirection logic (caller must choose matching arch/DLL).

## What source review proves / does not prove
- Proves intended HKCU-only, narrow, reversible behavior.
- Does **not** prove runtime execution on this device, actual COM/IE loading, permission/ASR acceptance, or real registry API outcomes. Execution is blocked by device policy (see blocker report).

## Issues / risks noted
- Utility is unsigned CI binary -> blocked by Defender ASR policy (operational risk, not code misbehavior).
- Manual equivalent (reg.exe) would also be a registry write and requires explicit user authorization; not performed.
- Bitness/registry view must match target IE host process.
