# BHO COM Activation Results (Phase 7.5.3G)

## Actual run (AUTHORIZED, disposable windows-2022 runner only)
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51620813607 (SUCCESS)
- Mode: AUTHORIZED_TEMPORARY_HKCU_RUNNER_ONLY
- Scope: HKCU-only registry writes on GitHub-hosted windows-2022 runner; no school laptop; no HKLM.

## Steps/evidence
- Dry-run precheck: `CoCreateInstance` before registration = `0x80040154` (REGDB_E_CLASSNOTREG).
- Temporary HKCU registration written (CLSID + InprocServer32 + ThreadingModel=Apartment + HKCU BHO key). `REGISTRATION_WRITTEN=HKCU_ONLY`.
- Post-registration: `COCREATE_IUNKNOWN_HRESULT=0x00000000` (S_OK), `IUNKNOWN_PTR=nonzero`.
- `QI_IObjectWithSite_HRESULT=0x00000000` (S_OK).
- Rollback: `ROLLBACK_DONE=1`, `CLSID_EXISTS=False`, `BHO_EXISTS=False`.

## Conclusion
- Per-user HKCU COM registration works on windows-2022 runner for the verified x64 `Phase75BhoSkeleton.dll`.
- Current BHO DLL loads and COM class factory/object creation works.
- `IObjectWithSite` is supported.
- This DOES NOT prove genuine IE discovered/loaded the BHO, SetSite called by IE, BeforeNavigate2, or IE->CEF rendering.
