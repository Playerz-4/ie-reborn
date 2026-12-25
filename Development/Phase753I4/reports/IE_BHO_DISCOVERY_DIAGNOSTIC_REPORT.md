# Phase 7.5.3I.4 IE BHO Discovery Diagnostic Report (Read-Only)

## Status
**READ-ONLY DIAGNOSTIC COMPLETE. No registry writes / no registration / no activation experiment / no policy or security changes.**

## Scope / evidence sources
- Prior authorized experiment (for context only): 7.5.3I.3 run 51668100443 (BLOCKED) — COM activation S_OK, but genuine IE11 did not load BHO; rollback OK.
- New read-only evidence (disposable GitHub Actions `windows-2022`, no BHO registration present):
  - Run 51795950631 (read-only discovery baseline): artifact `phase753i4-readonly-evidence`
  - Run 51796492118 (read-only deep policy read): artifact `phase753i4b-readonly`
- Corrected DLL (from 7.5.3I.3): `Phase75AtlIeIntegration.dll` SHA256 `EBCF31E2F8AE69D15CFCBF73B3CDB0411144B7FBE2FCDCEFECF42BC9FEAD78E2` (x64).

## 1) IE presence / process architecture
- x64 IE: `C:\Program Files\Internet Explorer\iexplore.exe` exists, version `11.00.20348.1`.
- x86 IE: `C:\Program Files (x86)\Internet Explorer\iexplore.exe` exists, version `11.00.20348.1`.
- Runner identity: `runneradmin` on `runnervm*`, 64-bit OS/process.
- 7.5.3I.3 observed both an x64 IE frame process (`C:\Program Files\Internet Explorer\iexplore.exe`, PID 4500) and an x86 IE process (`C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE`, PID 4572) after `InternetExplorer.Application` navigation; neither loaded `Phase75AtlIeIntegration.dll` (module count increased, BHO_MODULE_LOADED=False). BHO log missing.

## 2) BHO registry discovery state (read-only)
Current runner state (no test BHO registered):
- HKCU `...\Explorer\Browser Helper Objects`: **does not exist**.
- HKLM `...\Explorer\Browser Helper Objects` (64-bit view): exists; children = `{1FD49718-1D00-4B19-AF5F-070AF6D5D54C}`, `{3a32fd34-86aa-4d17-9d15-ee069d53f9dc}`.
- HKLM `...\WOW6432Node\...\Browser Helper Objects` (32-bit view): exists; same 2 CLSIDs.
- Target CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`: not present in HKCU/HKLM/ WOW6432Node CLSID or BHO or Ext\PreApproved/Settings locations (expected after rollback).
- HKLM/HKCU `Ext\Settings`: do not exist. Target CLSID Ext\Settings absent.

Interpretation (evidence-limited): the clean runner has only HKLM-registered BHOs (2 Microsoft CLSIDs, mirrored in 64/32 views). There is no existing HKCU BHO container. This does **not** prove HKCU BHOs are impossible on this OS, but it shows the environment's working baseline uses HKLM BHO discovery.

## 3) IE add-on / extension policy state (read-only)
- `HKCU\Software\Microsoft\Internet Explorer\Main` `Enable Browser Extensions` = `yes`.
- No `NoExtensions` value observed in HKCU Main.
- No `HKCU/HKLM Policies\...\Internet Explorer\Restrictions` keys found.
- `HKLM\Software\Policies\Microsoft\Internet Explorer\Main`: `DisableFirstRunCustomize=1` only.
- `HKLM\Software\Microsoft\Windows\CurrentVersion\Policies\Ext` exists (empty values) with child `CLSID`.
- `HKLM\Software\Microsoft\Windows\CurrentVersion\Policies\Ext\CLSID` contains: `{1FD49718-1D00-4B19-AF5F-070AF6D5D54C} = "1"` (String) and no other entries.
- `HKCU\...\Policies\Ext` not present.
- `HKLM\...\FeatureControl\FEATURE_ADDON_MANAGEMENT` contains only HelpPane.exe/prevhost.exe/wmplayer.exe = 1.
- No `HKCU FeatureControl` key.

Interpretation: there is an Extension Manager policy area present (`Policies\Ext\CLSID`) listing only one CLSID (`{1FD49718...}`, one of the preinstalled BHOs). We did **not** capture `RestrictToList`/`ListBox_Support_CLSID` values (they were not present in the queried keys), so we cannot prove allow-list enforcement was active. But the configuration is consistent with a locked-down/managed IE add-on environment where only preinstalled Microsoft BHO(s) are explicitly listed.

## 4) PM/EPM / isolation (observation only)
- Zone/Lockdown_Zones keys were queried read-only (artifact `pm_epm_state.json`); no EPM-bypass changes attempted.
- 7.5.3I.3 used `InternetExplorer.Application` (automation) which produced both x64 and x86 IE processes; this is consistent with IE frame/tab process separation, but we did not capture per-process integrity levels or EPM flags during that run.
- No Protected Mode/EPM setting was modified.

## 5) Correlation with 7.5.3I.3 (actual load attempt)
- During 7.5.3I.3 (temp HKCU registration, then IE automation): CoCreateInstance S_OK and QI(IObjectWithSite) S_OK for corrected DLL (class factory fixed). But IE processes did not load the DLL and BHO log was missing => no evidence of DLL load / `SetSite` / DWebBrowserEvents2 Advise / `BeforeNavigate2`.
- Rollback removed all created HKCU keys/values; post-rollback verification passed.

## 6) Most likely failure classification (evidence-based, not definitive)
**Best supported: IE never discovered/accepted the HKCU-registered BHO in this runner environment (discovery/policy/environment issue), not a class-factory/COM-registration issue.**

Evidence supporting this:
- Standalone COM activation succeeded (S_OK) and object implemented `IObjectWithSite` (7.5.3I.3).
- No DLL module load observed in IE processes; no BHO log file at all.
- Runner baseline uses HKLM BHO registrations only; no HKCU BHO container exists.
- `Policies\Ext\CLSID` allow-lists only `{1FD49718-1D00-4B19-AF5F-070AF6D5D54C}` (MS BHO) and no test CLSID was present/allow-listed.
- 7.5.3G previously also saw no IE BHO load even with HKLM COM activation context (different DLL/build line) — consistent with environment/policy/discovery constraints, though not identical proof.

Not proven / cannot conclude:
- That HKCU BHO discovery is categorically unsupported on Server 2022 IE11 (only unobserved here).
- That policy allow-list enforcement was the sole blocker (RestrictToList not captured).
- That IE discovered but rejected the BHO before load (no rejection event/log captured).
- That DLL load was attempted and failed (no loader-snap/ETW evidence; no BHO log).

## 7) Recommended next step (read-only first; any registry change needs explicit authorization)
1. **Read-only**: capture `HKLM/HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\Ext` values including `ListBox_Support_CLSID`, `RestrictToList`, `IgnoreFrameApprovalCheck`, `VersionCheckEnabled`; enumerate `Policies\Ext\CLSID` fully; capture per-zone 1200/1400/CurrentLevel and EPM/Protected Mode flags.
2. **Read-only**: inspect the two preinstalled BHO CLSID registrations (HKLM 64/32 CLSID/InprocServer32/Implemented Categories) as reference for a known-good IE-loaded BHO on this runner.
3. **Only if separately explicitly authorized**: rerun a disposable-runner experiment registering the corrected x64 DLL in **HKLM 64-bit BHO + CLSID** (and matching WOW6432 if needed) with full snapshot/rollback, to test HKLM discovery hypothesis. This is a different scope than previously authorized HKCU experiment.
4. Keep PreApproved/NoExplorer/Flags semantics evidence-based; do not treat them as approval bypasses.

## 8) What remains unproven
- Genuine IE11 BHO load / SetSite / DWebBrowserEvents2 Advise / BeforeNavigate2.
- IE-originated navigation ticket / authenticated named-pipe IPC.
- Any CEF page rendering.
- Exact rejection reason (policy vs discovery location vs process model vs integrity).

## Restrictions respected
No registry writes. No registration/unregistration. No HKCU/HKLM modifications. No policy/security/PM/EPM/Defender/ASR/UAC bypass. No local laptop changes. No new activation experiment. No Jade GPL code.
