# Genuine IE BHO Loading Results (Phase 7.5.3G)

## Run A (AUTHORIZED, HKCU-only, disposable windows-2022 runner)
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51621688697 (SUCCESS)
- HKCU registration (x64 DLL, native view) then rolled back.
- Evidence: `InternetExplorer.Application` COM object OK; navigated `about:blank`.
  - PID 3256 `C:\Program Files\Internet Explorer\iexplore.exe` (x64) — MODULE_COUNT=91, `BHO_MODULE_LOADED=False`
  - PID 6568 `C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE` (x86) — MODULE_COUNT=93, `BHO_MODULE_LOADED=False`
- Rollback confirmed: CLSID_EXISTS=False, BHO_EXISTS=False

## Run B (AUTHORIZED, HKLM COM+BHO discovery, disposable windows-2022 runner)
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51633005165 (SUCCESS)
- DLL verified before registration: x64 `Phase75BhoSkeleton.dll` (SHA256 `FFAC6122F8297F36EFA97C0EF575DCDE29BFEE6C77631B247D4A88E9D85FC64C`, MACHINE 0x8664, exports DllGetClassObject/DllCanUnloadNow/DllMain present). Built from current source (`8985e98`) with runtime log instrumentation.
- HKLM registration written (temporary): `HKLM\SOFTWARE\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (+ InprocServer32 Apartment, verified DLL path) and `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`.
- CoCreateInstance after HKLM registration: `0x00000000` (S_OK), IObjectWithSite QI: `0x00000000` (S_OK).
- Genuine IE11 test: `InternetExplorer.Application` COM object OK; navigated `about:blank` then `http://example.com`.
  - PID 856 `C:\Program Files\Internet Explorer\iexplore.exe` (x64) — MODULE_COUNT 86->106, `BHO_MODULE_LOADED=False` (pre and post navigation)
  - PID 3740 `C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE` (x86) — MODULE_COUNT 78->101, `BHO_MODULE_LOADED=False` (pre and post navigation)
- BHO instrumentation log (`%TEMP%\ie_reborn_bho.log`): **missing** (no SetSite/ConnectSink/BeforeNavigate2 events recorded).
- Rollback confirmed: ROLLBACK_DONE=1, CLSID_EXISTS=False, BHO_EXISTS=False.

## Result
- **Outcome B (confirmed twice):** COM activation succeeds (HKCU and HKLM), but genuine IE11 did not load the BHO DLL module and no BHO SetSite/BeforeNavigate2 instrumentation was observed.

## Not proven / not completed
- No genuine IE BHO load.
- No SetSite by IE (no log, no module load).
- No DWebBrowserEvents2 connection / BeforeNavigate2 delivery from IE.
- No genuine IE-originated authenticated IPC.
- No visible IE->CEF rendering.

## Notes (non-conclusive)
- x64 HKLM registration was used; the observed x86 IE tab process would require WOW6432Node registration/x86 DLL for 32-bit BHO loading. The x64 IE frame process also did not load the DLL.
- Possible environment factors (not proven): IE extension policy/Protected Mode/Enhanced Protected Mode/compatibility constraints on Server 2022. No policy/security bypass was attempted.
