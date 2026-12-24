# Genuine IE BHO Loading Results (Phase 7.5.3G)

## Actual run (AUTHORIZED, disposable windows-2022 runner only)
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51621688697 (SUCCESS)
- HKCU registration written (x64 DLL, native view) then rolled back.

## Evidence
- `InternetExplorer.Application` COM object: OK
- Navigated: `about:blank`
- Observed processes:
  - PID 3256 `C:\Program Files\Internet Explorer\iexplore.exe` (x64) — MODULE_COUNT=91, `BHO_MODULE_LOADED=False`
  - PID 6568 `C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE` (x86) — MODULE_COUNT=93, `BHO_MODULE_LOADED=False`
- Rollback confirmed: CLSID_EXISTS=False, BHO_EXISTS=False

## Result
- **COM activation succeeded** (S_OK) but **BHO DLL module was NOT observed loaded** in either IE process.

## Likely factors (not fully proven)
- x64 DLL registered in native HKCU view only; x86 IE process would need WOW6432Node registration + x86 DLL.
- HKCU BHO discovery may not be honored by IE on this image (empirical result suggests not, under this setup).
- IE process model / protected mode / tab-host architecture may affect BHO loading.

## Not proven
- No SetSite log (BHO has no instrumentation log); module absence is strong negative evidence but not a full COM trace.
