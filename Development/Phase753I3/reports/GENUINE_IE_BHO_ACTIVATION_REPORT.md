# Phase 7.5.3I.3 Genuine IE BHO Activation Report

## Final status: BLOCKED (class factory/COM activation fixed; genuine IE11 did NOT load BHO)

## 1. Run / commit
- Workflow run: https://github.com/Playerz-4/ie-reborn/actions/runs/51668100443 (SUCCESS; rollback verified)
- Ref/branch: `phase75-ie-integration` (HEAD `7f5dbd8`, includes 7.5.3I.2 fixes `0b5b043`/`1a9a178` and rollback hardening `9b3345d`)
- Workflow: `.github/workflows/test-phase753i1-x64-bho-activation.yml`
- Exact authorization input: `YES_AUTHORIZE_PHASE753I1_HKCU_X64`
- Scope: disposable GitHub Actions `windows-2022` only; HKCU x64 BHO only; no local laptop changes.

## 2. Runner environment
- GitHub Actions `windows-2022` (disposable)
- IE present: x64 `C:\Program Files\Internet Explorer\iexplore.exe` (11.00.20348.1), x86 `C:\Program Files (x86)\Internet Explorer\iexplore.exe` (11.00.20348.1)

## 3. DLL (corrected build from fixed source)
- `Phase75AtlIeIntegration.dll`
- SHA256: `EBCF31E2F8AE69D15CFCBF73B3CDB0411144B7FBE2FCDCEFECF42BC9FEAD78E2`
- Machine: `0x8664` (x64)
- Exports: `DllGetClassObject`, `DllCanUnloadNow`, `DllRegisterServer`, `DllUnregisterServer` = true
- Built from checked-out `phase75-ie-integration` source (contains `OBJECT_ENTRY_AUTO` fix).

## 4. Original registry snapshot evidence
- Pre-write snapshot captured (`SNAPSHOT_CAPTURED=YES`).
- Artifact: `registry_snapshot_before.json` (uploaded).
- Planned values recorded (`planned_hkcu_values.json`).
- Before-state captured (`hkcu_before.json`).

## 5. Temporary registration (HKCU only, approved values only)
- `REGISTRATION_APPLIED=HKCU_TEMP_X64`
- BHO CLSID only: `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (no DocObject).
- Created keys: CLSID, InprocServer32, BHO discovery key, PreApproved key.
- Created values: CLSID default (`IE Reborn BHO (Phase 7.5 ATL)`), InprocServer32 default (absolute x64 DLL path), `ThreadingModel=Apartment`, BHO `NoExplorer=1` (DWORD).
- Changed pre-existing values: none.
- No HKLM. No Flags writes/deletes. No policy/Defender/ASR/UAC/PM/EPM bypass.

## 6. CoCreateInstance / IObjectWithSite
- `COCREATE_HRESULT=0x00000000` (S_OK) — in-process COM activation succeeded.
- `QI_IObjectWithSite_HRESULT=0x00000000` (S_OK).
- Interpretation: corrected ATL class factory/object map is functional. This is **not** evidence that genuine IE loaded the BHO.

## 7. Genuine IE11 process/module evidence
- `InternetExplorer.Application` COM object: OK.
- Navigation: `about:blank`, then `https://example.com` (controlled public test page).
- Observed IE processes (before and after navigation):
  - PID 4500 `C:\Program Files\Internet Explorer\iexplore.exe` (x64): MODULE_COUNT 86 -> 107, `BHO_MODULE_LOADED=False` (before and after)
  - PID 4572 `C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE` (x86): MODULE_COUNT 78 -> 115, `BHO_MODULE_LOADED=False` (before and after)
- No `Phase75AtlIeIntegration.dll` module observed in any IE process.

## 8. SetSite() evidence
- `%TEMP%\ie_reborn_bho_atl.log`: **MISSING** (`BHO_ATL_LOG_MISSING`).
- No `SetSite` event.

## 9. DWebBrowserEvents2 Advise evidence
- No `ConnectSinkOk`/advise event (log missing).

## 10. BeforeNavigate2 evidence
- No `BeforeNavigate2` event (log missing).

## 11. Navigation ticket / authenticated IPC evidence
- Not reached. Genuine IE did not load BHO; no IE-originated navigation entered the ReB0rn path. No ticket/IPC evidence.

## 12. Rollback result
- `ROLLBACK_OK` (workflow step passed).
- `registry_rollback.json`: Ok=true, RestoredValues=[], RemovedValues=4, RemovedKeys=4, Skipped=[], Errors=[].
- Removed only experiment-created values/keys. No pre-existing value restoration needed (none changed).

## 13. Post-rollback verification
- Workflow compared post-rollback state against original snapshot and would fail loudly on mismatch; run succeeded (no rollback failure/mismatch reported).
- No temporary registration left behind (per rollback result).

## 14. Remaining blockers / limitations
- Genuine IE11 on the disposable runner did **not** load the HKCU-registered x64 BHO despite successful COM activation. Root cause not yet proven.
- Possible factors to investigate (read-only diagnosis first): IE add-on/BHO policy state (`NoAdd-ons`, extension policy), HKCU BHO discovery behavior on Server 2022/IE11, x64 frame vs tab process/bitness, EPM/PM process model, integrity level, NoExplorer meaning, IE feature controls. No policy/security bypass allowed.
- x86 registration not tested (not authorized). HKLM not tested (not authorized). DocObject not registered.
- CEF rendering not tested (blocked earlier in chain).

## Honest conclusion
**BLOCKED** for genuine IE activation. The Phase 7.5.3I.2 class-factory defect is fixed (CoCreateInstance + IObjectWithSite S_OK for corrected DLL). However, genuine IE11 x64 did not load `Phase75AtlIeIntegration.dll` and no SetSite/Advise/BeforeNavigate2 callbacks were observed. Therefore IE->ReB0rn navigation interception/IPC/CEF rendering remains unproven.
