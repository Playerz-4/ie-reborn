# COM Registration Dry Run (Phase 7.5.3G)

## Actual run (dry-run, NO registry writes)
- Workflow: `Phase 7.5.3G BHO Registration Dry-Run / Authorized Experiment`
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51619821921 (SUCCESS, windows-2022)
- Mode: `DRY_RUN (no registry writes)`

## Evidence
- Downloaded CI artifact Phase75 run 51602007484 (x64).
- DLL: `Phase75BhoSkeleton.dll` SHA256 `E7280D52E5E8F15002AE1684769E230DD156D623E11B16B7F3BE6FF276EDCD5B`, size 57856.
- PE machine: `0x8664` (x64).
- Exports: DllGetClassObject=True, DllCanUnloadNow=True, DllMain=True, DllRegisterServer=False, DllUnregisterServer=False.
- Actual CoCreateInstance(ReB0rn CLSID, IUnknown, CLSCTX_INPROC_SERVER): `0x80040154` (REGDB_E_CLASSNOTREG).

## Proposed HKCU keys (printed, NOT written)
- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` = `IE Reborn BHO (Phase 7.5)`
- `...\InprocServer32` = `<runner temp absolute path to verified x64 Phase75BhoSkeleton.dll>`
- `...\InprocServer32\ThreadingModel` = `Apartment`
- `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` = `IE Reborn BHO`

## Result
Dry-run PASS. No registry writes. Ready for explicitly authorized disposable-runner experiment.
