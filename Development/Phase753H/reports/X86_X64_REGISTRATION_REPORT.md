# x86 / x64 Registration Report (Phase 7.5.3H)

## Current state
- Phase75 BHO builds for x86 and x64 exist (CI).
- Phase 7.5.3G tested x64 DLL COM activation (S_OK) and HKCU/HKLM x64 registration on runner; no x86 registration test performed.
- Genuine IE on windows-2022 launched both x64 and x86 iexplore processes during test; BHO DLL not loaded in either.

## Required
- Separate x86 and x64 BHO DLLs and (future) DocObject DLLs.
- Register per architecture in correct registry view:
  - x64: 64-bit view (KEY_WOW64_64KEY / native 64-bit regsvr32 context).
  - x86: 32-bit view (KEY_WOW64_32KEY / SysWOW64 regsvr32 context).
- BHO discovery key must exist in view matching IE host process bitness.
- Do not assume x64 registration covers x86 IE tab/frame processes.

## Dry-run plan (not executed)
1. Build x86 and x64 DLLs from same source revision; record hashes/PE machine.
2. On disposable runner only (authorized): register x64 DLL in 64-bit view; test x64 IE. Roll back.
3. Register x86 DLL in 32-bit view; test x86 IE. Roll back.
4. Only if authorized: test combined registration for both views.

## Evidence status
- x64 COM activation: PASS (HKCU/HKLM). x86 COM activation: NOT TESTED.
- Genuine IE x64 load: NOT OBSERVED. Genuine IE x86 load: NOT OBSERVED.
