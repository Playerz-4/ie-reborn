# BHO COM Activation Report (Phase 7.5.3E)

## Attempted (actual)
- In-process COM call from 64-bit PowerShell:
  - `CoInitializeEx(COINIT_APARTMENTTHREADED)`
  - `CoCreateInstance(CLSID={D7A4B8C1-6D31-4F2A-9E55-100000000001}, IID_IUnknown, CLSCTX_INPROC_SERVER)`

## Result
- `HRESULT=0x80040154 (REGDB_E_CLASSNOTREG)`

## Root cause
- ReB0rn CLSID not registered in HKCU/HKLM/HKLM WOW6432Node Classes\CLSID (read-only check).

## Not attempted
- Registry writes / regsvr32 / manual HKCU registration (no explicit authorization).
- DllRegisterServer (not exported).
