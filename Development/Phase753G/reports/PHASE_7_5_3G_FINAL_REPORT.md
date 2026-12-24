# Phase 7.5.3G Final Report

## Status: PARTIAL / NEGATIVE for genuine IE load — COM activation PASS (HKCU + HKLM, runner-only); genuine IE BHO loading NOT observed

## Preserved
- Prior baselines/sections preserved (through Section 44 on master report).

## Authorized scope (executed)
- Run A: user explicitly authorized temporary HKCU-only registration on disposable GitHub-hosted windows-2022 runner only.
- Run B: user explicitly authorized temporary HKLM registration experiment on disposable GitHub-hosted windows-2022 runner only, with strict conditions (verify correct x64 DLL before registration; register CLSID+InprocServer32+BHO key; test genuine IE11 x64 load/SetSite/DWebBrowserEvents2/BeforeNavigate2; capture evidence; rollback+verify removal; no school laptop; no policy/Defender/ASR/UAC/sandbox bypass; no unrelated registry keys). All conditions followed.

## Actual results
- Dry-run (no writes): https://github.com/Playerz-4/ie-reborn/actions/runs/51619821921 SUCCESS — pre-reg CoCreateInstance = 0x80040154.
- Run A (HKCU COM test): https://github.com/Playerz-4/ie-reborn/actions/runs/51620813607 SUCCESS — CoCreateInstance S_OK, IObjectWithSite QI S_OK, rollback confirmed.
- Run A (HKCU IE module-load): https://github.com/Playerz-4/ie-reborn/actions/runs/51621688697 SUCCESS — IE navigated about:blank; x64+x86 iexplore.exe did NOT load Phase75BhoSkeleton.dll; rollback confirmed.
- Run B (HKLM, verified DLL + instrumentation): https://github.com/Playerz-4/ie-reborn/actions/runs/51633005165 SUCCESS
  - DLL verified before registration: SHA256 `FFAC6122F8297F36EFA97C0EF575DCDE29BFEE6C77631B247D4A88E9D85FC64C`, x64 (0x8664), exports present. Built from source commit `8985e98` (includes BHO runtime log instrumentation).
  - HKLM COM+BHO keys written temporarily (only requested keys), CoCreateInstance S_OK, IObjectWithSite QI S_OK.
  - Genuine IE11 test: InternetExplorer.Application navigated about:blank + http://example.com. x64 PID 856 and x86 PID 3740 both `BHO_MODULE_LOADED=False` (before and after navigation); module counts increased but BHO DLL absent. BHO log missing (no SetSite/BeforeNavigate2).
  - Rollback confirmed: CLSID_EXISTS=False, BHO_EXISTS=False.

## Outcome
- **Outcome B (confirmed):** COM activation succeeds under HKCU and HKLM. Genuine IE11 did NOT load the ReB0rn BHO under tested registrations on windows-2022.

## Not completed / not claimed
- Genuine IE BHO load: NOT observed.
- SetSite by IE: NOT observed.
- DWebBrowserEvents2 / BeforeNavigate2 from IE: NOT observed.
- Genuine IE-originated authenticated IPC -> CEF 156: NOT TESTED (blocked by no genuine IE BHO load; per instruction, continue only after successful activation).
- Visible IE->CEF rendering: NOT TESTED.

## Security
- No HKLM/HKCU writes on school laptop. No policy/Defender/ASR/UAC bypass. No --no-sandbox. No unrelated registry keys. All runner registry writes rolled back and verified removed.
