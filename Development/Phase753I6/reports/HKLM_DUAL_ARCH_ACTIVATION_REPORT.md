# Phase 7.5.3I.6 HKLM Dual-Architecture BHO Activation Report

## Final status: BLOCKED (HKLM dual-arch registration + COM activation succeeded; genuine IE11 still did NOT load BHO)

## Scope (authorized)
User authorization: `AUTHORIZE PHASE 7.5.3I.6 HKLM DUAL-ARCH`.
Disposable GitHub Actions `windows-2022` only. Temporary HKLM 64-bit + WOW6432Node registration for BHO CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` only (CLSID/InprocServer32/ThreadingModel + BHO discovery/NoExplorer), verified x64/x86 DLLs, genuine IE11 evidence collection, automatic rollback + post-rollback verification. No HKCU/DocObject/PreApproved/Flags/policy/PM-EPM/Defender/ASR/UAC/local-laptop changes.

## 1. Run / commit
- Workflow run: https://github.com/Playerz-4/ie-reborn/actions/runs/51833274738 (SUCCESS)
- Ref: `phase75-ie-integration` (HEAD at execution included `20490cb` workflow diagnostic fix; prep commit `5da66bc`)
- Workflow dispatch copy on main: `802c12e`
- Exact input: `authorize_phase753i6_hklm_dual_arch=YES_AUTHORIZE_PHASE753I6_HKLM_DUAL_ARCH`

## 2. Built DLLs (verified)
| Arch | SHA256 | Machine | Exports |
|---|---|---:|---|
| x64 | `1F3CFB4A443A85B1D15EEC6C29C7C2A8F77F6B07D7D8D35243F3537E287C38F8` | 0x8664 | DllGetClassObject/CanUnloadNow/RegisterServer/UnregisterServer OK |
| x86 | `F7BAC45721945BFB11E117FAF27E979E7073660CE31754014D17D51DFB1E9810` | 0x014C | OK |

## 3. Registration (HKLM dual-arch, temporary)
- Pre-write snapshot captured: `registry_snapshot_before.json`.
- Apply: 6 keys created, 8 values created, 0 changed pre-existing values (`registry_apply.json`).
- Wrote target CLSID only:
  - HKLM 64-bit `Classes\CLSID\{...0001}` + InprocServer32 (x64 DLL path) + ThreadingModel=Apartment
  - HKLM 64-bit `Browser Helper Objects\{...0001}` + NoExplorer=1 (DWORD)
  - HKLM WOW6432Node equivalents + x86 DLL path
- No PreApproved/Flags/Policies/Ext/PM-EPM/HKCU changes.

## 4. COM activation
- x64 in-proc: `X64_COCREATE_HRESULT=0x00000000` (S_OK)
- x64 QI: `X64_QI_IObjectWithSite_HRESULT=0x00000000` (S_OK)
- Interpretation: COM/class factory/registration works for corrected dual-arch DLLs. Not evidence of IE BHO loading.

## 5. Genuine IE11 activation evidence
- `InternetExplorer.Application` COM object: OK
- Navigated: `about:blank`, then `https://example.com`
- Observed processes:
  - PID 832 `C:\Program Files\Internet Explorer\iexplore.exe` (x64): module count 86 -> 106, **BHO_MODULE_LOADED=False** before/after
  - PID 5288 `C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE` (x86): module count 78 -> 115, **BHO_MODULE_LOADED=False** before/after
- BHO ATL log (`%TEMP%\ie_reborn_bho_atl.log`): **MISSING**

## 6. Callback evidence
- SetSite: **NO EVIDENCE** (log missing)
- DWebBrowserEvents2 Advise: **NO EVIDENCE**
- BeforeNavigate2: **NO EVIDENCE**
- IE-originated authenticated IPC / CEF rendering: **NOT REACHED**

## 7. Rollback / post-rollback verification
- `registry_rollback.json`: Ok=true, RestoredValues=[], RemovedValues=8, RemovedKeys=6, Skipped=[], Errors=[]
- All experiment-created keys/values removed. No pre-existing values changed.
- Post-rollback snapshot comparison passed (workflow succeeded; no mismatch failure).

## 8. Conclusion
**BLOCKED.** HKLM dual-arch registration for the corrected ATL BHO (both 64-bit and WOW6432Node) plus standalone COM activation/QI succeeded, but genuine IE11 still did not load the DLL in either x64 or x86 IE process and produced no SetSite/Advise/BeforeNavigate2 evidence. This rules out "HKCU-only/x64-only registration" as the sole cause. Remaining likely causes (unproven): IE add-on policy/allow-list enforcement semantics on this runner, IE11 hardening/EPM/protected-mode/LCIE process model, or other IE BHO loading restrictions. No security/policy bypass was attempted.
