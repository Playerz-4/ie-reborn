# HKCU Registration Plan (Phase 7.5.3I.1, read-only prep)

## Authorization status
- **NO registry writes authorized by this task.** Read-only prep only.
- Previous Phase 7.5.3G authorization does NOT authorize this experiment.
- Registration stage requires explicit user authorization for this exact experiment.

## Exact scope requested
- x64 only, genuine IE11, disposable Windows Server 2022 GitHub-hosted runner.
- Temporary per-user HKCU registration only. No machine-wide/HKLM registration.
- In scope (subject to exact authorization): BHO CLSID, InprocServer32, ThreadingModel, IE BHO discovery registration, NoExplorer where justified, implemented COM categories where justified, PreApproved for applicable BHO CLSID, Flags inspection+backup.
- Out of scope: DocObject registration, x86, HKLM, Flags deletion/modification, PM/EPM/Defender/ASR/UAC/policy changes, --no-sandbox, school laptop, Original/C2/C3, Jade/Vega GPL source copy.

## Exact HKCU values planned (would be created only after explicit authorization)

For CLSID {D7A4B8C1-6D31-4F2A-9E55-100000000001} and verified x64 DLL absolute path:

| Path | Name | Type | Value | Notes |
|---|---|---|---|---|
| HKCU:\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001} | (Default) | REG_SZ | IE Reborn BHO (Phase 7.5 ATL) | COM class registration (per-user) |
| HKCU:\Software\Classes\CLSID\{...}\InprocServer32 | (Default) | REG_SZ | <absolute verified x64 DLL path> | Must point to verified DLL |
| HKCU:\Software\Classes\CLSID\{...}\InprocServer32 | ThreadingModel | REG_SZ | Apartment | Matches ATL STA object |
| HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{...} | NoExplorer | REG_DWORD | 1 | Jade-parity marker; meaning/effect to be evidenced (not assumed) |
| HKCU:\Software\Microsoft\Windows\CurrentVersion\Ext\PreApproved\{...} | (key only) | - | - | Per-user experiment location; PreApproved effect NOT assumed; MS docs mark PreApprovedAddons unattended setting deprecated (Win 8.1+). HKLM PreApproved is out of scope because HKCU-only constraint. |

## Explicitly NOT planned
- No HKLM writes.
- No Wow6432Node/x86 registration.
- No DocObject CLSID registration.
- No implemented-category registration (COM categories are typically HKCR/HKLM category registration; not added in this HKCU-only minimal plan unless separately authorized and mapped to HKCU-safe equivalent). 
- No Flags value deletion/modification.
- No policy changes.

## Pre-flight checks (read-only, in workflow)
- Confirm windows-2022 runner.
- Confirm IE11 x64 exists and capture version.
- Build x64 DLL from source and verify SHA256/machine/exports.
- Inspect existing HKCU keys/values for CLSID and capture Flags type/data if present.
- Print planned values JSON.

## Rollback plan
- Record whether each target key pre-existed before write.
- On completion/failure (always): remove only keys created by this experiment; do not remove pre-existing keys.
- Verify CLSID/BHO/PreApproved HKCU keys absent after rollback.
- Preserve evidence artifacts.

## Workflow
- .github/workflows/test-phase753i1-x64-bho-activation.yml
- Default input NO => read-only prep only.
- Write stage requires exact input YES_AUTHORIZE_PHASE753I1_HKCU_X64.
