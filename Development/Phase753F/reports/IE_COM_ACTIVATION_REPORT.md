# IE COM Activation Report (Phase 7.5.3F)

## Actual results (windows-2022 runner)
- ReB0rn CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`: `CoCreateInstance` HRESULT `0x80040154` (REGDB_E_CLASSNOTREG). Expected (not registered).
- `InternetExplorer.Application` (`0002df01-0000-0000-c000-000000000046`): `CreateInstance` succeeded (`System.__ComObject`).

## Meaning
- IE COM registration is present/activatable on the runner.
- ReB0rn BHO is not registered and therefore cannot be loaded by IE/COM.

## Not tested
- ReB0rn CLSID COM activation after registration (requires explicit authorization for temporary HKCU writes on disposable runner).
