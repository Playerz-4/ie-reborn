# Phase 7.5.3I.9.2 — HKCU Per-User BHO Discovery & EPM Compatibility Feasibility

## Status
**READ-ONLY INVESTIGATION COMPLETE. No registry writes / no experiments / no security changes.**

## 1. Executive summary
- **Goal:** determine whether ReB0rn BHO can be loaded in genuine `iexplore.exe` via per-user HKCU registration with no admin requirement.
- **COM registration (HKCU):** **Supported by Windows COM** (per-user COM classes under `HKCU\Software\Classes`; merged into `HKEY_CLASSES_ROOT`). I.3 proved CoCreateInstance + QI(IObjectWithSite) S_OK using HKCU CLSID registration.
- **IE BHO discovery (HKCU):** **No documented Microsoft support found.** Primary BHO documentation (MSDN/AskPerf/MSKB/Wikipedia summary) specifies HKLM `...\Browser Helper Objects` only. I.3 already tested HKCU BHO discovery key (`HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}`) + HKCU COM registration (x64) — genuine IE did **not** load the BHO (no module, no DllMain/log, no callbacks) despite COM S_OK.
- **HKLM BHO discovery:** documented and used by known-good BHOs, but requires admin/machine write.
- **EPM/AppContainer:** independent possible blocker (I.9.1). Not confirmed. ReB0rn lacks AppContainerCompatible category and was tested from workspace path.
- **Final classification:** **B. Partial HKCU support only** — COM can be registered per-user; BHO discovery still requires machine-wide (HKLM) registration per available documentation/evidence. The desired "genuine IE + HKCU discovery + admin-free" route is **not supported by evidence**.

## 2. Previous HKCU experiment reconstruction (I.3)

Sources: `Development/Phase753I3/reports/GENUINE_IE_BHO_ACTIVATION_REPORT.md`, `Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/*`, `Development/Phase753I1/scripts/HkcuBhoExperiment.ps1`.

| Aspect | I.3 actual value |
|---|---|
| Run | https://github.com/Playerz-4/ie-reborn/actions/runs/51668100443 (SUCCESS, rollback verified) |
| Scope | Disposable windows-2022, HKCU x64 only, explicit auth `YES_AUTHORIZE_PHASE753I1_HKCU_X64` |
| DLL | `Phase75AtlIeIntegration.dll` SHA256 `EBCF31E2F8AE69D15CFCBF73B3CDB0411144B7FBE2FCDCEFECF42BC9FEAD78E2`, x64 (0x8664), exports OK |
| CLSID | `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` |
| COM class registration (HKCU) | `HKCU\Software\Classes\CLSID\{CLSID}` default=`IE Reborn BHO (Phase 7.5 ATL)`; `...\InprocServer32` default=absolute x64 DLL path; `ThreadingModel=Apartment` |
| BHO discovery registration | `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}` value `NoExplorer=DWORD 1` |
| PreApproved | `HKCU\Software\Microsoft\Windows\CurrentVersion\Ext\PreApproved\{CLSID}` key-only |
| HKLM | None |
| WOW6432Node / 32-bit | **None** (x64 only) |
| COM result | `CoCreateInstance=0x00000000` (S_OK), `QI(IObjectWithSite)=0x00000000` (S_OK) |
| Genuine IE result | x64 frame PID 4500 + x86 tab PID 4572 observed; `BHO_MODULE_LOADED=False` before/after navigation; BHO ATL log missing; no SetSite/Advise/BeforeNavigate2 |
| Rollback | Ok=true, removed 4 values/4 keys, 0 errors, post-rollback verified |

**Discovery vs COM separation (I.3):**

| Registration kind | HKCU path used | Present in I.3 |
|---|---|---|
| COM CLSID class | `HKCU\Software\Classes\CLSID\{CLSID}` | Yes |
| COM InprocServer32 | `HKCU\Software\Classes\CLSID\{CLSID}\InprocServer32` | Yes (x64 only) |
| BHO discovery | `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}` | Yes (HKCU location) |
| Ext PreApproved | `HKCU\Software\Microsoft\Windows\CurrentVersion\Ext\PreApproved\{CLSID}` | Yes (key only) |

**What I.3 did NOT test:** HKLM BHO discovery + HKCU COM split; 32-bit/WOW6432Node COM/discovery under HKCU; AppContainerCompatible category; Program Files/AppContainer-readable DLL path; non-EPM runner state.

## 3. BHO discovery documentation

| Source | What it says |
|---|---|
| Microsoft MSDN "Browser Helper Objects: The Browser the Way You Want It" (archived) | IE looks up "that key" and loads CLSIDs stored there; sample registers under **HKLM** `...\Explorer\Browser Helper Objects`; "BHO is a COM server..." |
| Microsoft TechCommunity AskPerf "The Basics of Browser Helper Objects" | "relevant registry key is: **HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects**. If this key exists..." |
| MSKB 179230 (archive, cited in prior reports) | HKLM BHO key; in-proc DLL; implements IObjectWithSite. |
| Wikipedia BHO (summary of MS behavior) | Checks **HKEY_LOCAL_MACHINE**\...\Browser Helper Objects for CLSID subkeys. |
| osquery `ie_extensions.cpp` (inventory tool, not IE) | Checks **both HKLM and HKCU** (and WOW6432Node) BHO keys for enumeration/inventory. *This is an inventory convention, not evidence IE loads from HKCU.* |

**Conclusion:** Microsoft primary docs consistently document **HKLM** BHO discovery. No Microsoft doc found stating IE enumerates HKCU BHO discovery. osquery's HKCU check is a weak inventory signal only.

## 4. COM per-user registration analysis
- Windows supports per-user COM class registration in `HKCU\Software\Classes\CLSID\...` (MS Learn "HKEY_CLASSES_ROOT Key": HKCR merges `HKCU\Software\Classes` and `HKLM\Software\Classes`; per-user takes precedence for COM class info in user context).
- I.3 confirms practical COM activation from HKCU registration: `CoCreateInstance` S_OK and `QI(IObjectWithSite)` S_OK.
- **Therefore COM class registration can use HKCU** (for COM activation). This is necessary but not sufficient for IE BHO loading.

## 5. Registry view / architecture analysis
- 64-bit process sees 64-bit registry view by default; 32-bit process sees WOW6432Node. Per-user `HKCU\Software\Classes` also has WOW6432Node behavior for 32-bit class registration (`HKCU\Software\Classes\Wow6432Node\CLSID` / mapped views) on 64-bit Windows.
- I.3 used x64-only HKCU registration and x64 DLL. It did not register a 32-bit/WOW6432Node HKCU COM or BHO entry. The x86 IE tab process (PID 4572) would require a 32-bit registration.
- I.6/I.9 used HKLM 64-bit + WOW6432Node (both views) and still no IE load - so missing 32-bit view was not the sole cause in I.6/I.9. For I.3 specifically, missing WOW64 is an additional incompleteness.
- **I.3 was not a complete dual-arch HKCU test.** It was a valid x64 HKCU COM/discovery test.

## 6. EPM/AppContainer analysis (independent)
- I.9.1: EPM/AppContainer incompatibility is a leading documented candidate for the no-load result. Missing CATID_AppContainerCompatible `{59fb2056-d625-48d0-a944-1a85b5ab2640}`; DLL in workspace path (not AppContainer-readable Program Files).
- This is independent of HKCU vs HKLM discovery. Even if HKCU discovery were supported, EPM could still block.
- Not confirmed (no runner EPM/integrity evidence).

## 7. DLL accessibility (per-user install)
- Per-user DLL location (e.g. `%LOCALAPPDATA%`) is writable by user (admin-free install possible) but may be unreadable by AppContainer/EPM IE content process depending on ACLs/integrity.
- Current tests used runner workspace path (accessible to normal process; AppContainer readability unknown).
- x86/x64 separate DLLs required for mixed IE process model.
- Code signing/trust may also affect add-on loading in hardened environments (not evidenced).

## 8. Alternative genuine IE extension mechanisms (not equivalent to BHO)
| Mechanism | Can get BeforeNavigate2/navigation events in IE? | Admin-free per-user? | Genuine IE? | Notes |
|---|---|---|---|---|
| BHO (IObjectWithSite + WebBrowser2 events) | Yes (documented) | Discovery not HKCU-documented; HKLM needs admin | Yes | Desired path, but discovery/admin/EPM blockers |
| Toolbar/Band (DeskBand/Explorer bar) | Different UI contract; not same as BHO nav hook | HKLM registration typical | Yes | Not equivalent |
| ActiveX control | Only when loaded/instantiated by page | Per-user COM possible; not auto-loaded by IE | Yes but page-driven | Not equivalent to BHO auto-load |
| Menu/accelerator extension | Not navigation interception | Varies | Yes | Not equivalent |
| MIME handler/doc object | Different purpose | Registry needed | Yes | Not equivalent |

No documented genuine-IE per-user auto-load navigation-hook mechanism identified that replaces BHO without machine-wide discovery.

## 9. Feasibility matrix

| Requirement | HKCU COM registration | HKCU BHO discovery | Genuine IE compatibility | Admin-free |
|---|---|---|---|---|
| x64 IE support | Confirmed (I.3 COM S_OK) | Unsupported by docs / Observed negative (I.3) | Unverified (no load) | Confirmed for COM reg; Unsupported for discovery |
| x86 IE support | Documented (HKCU\Software\Classes WOW64) but Unverified in I.3 | Unsupported by docs / Unverified | Unverified | Confirmed for COM reg; Unsupported for discovery |
| COM activation | Confirmed (I.3 S_OK) | Not applicable | Confirmed (standalone COM) | Confirmed |
| BHO discovery | Not applicable | Unsupported by MS docs; Observed negative (I.3 HKCU key) | Not confirmed | Unsupported (HKLM documented) |
| EPM compatibility | Not applicable | Not applicable | Unverified (leading blocker) | Unverified (may require Program Files/registration) |
| Per-user DLL location | Confirmed for file placement | Not applicable | Unverified (AppContainer ACL) | Confirmed for placement; Unverified for load |

## 10. Final classification
**B. Partial HKCU support only.**

- COM class registration can be moved to HKCU (confirmed).
- IE BHO discovery cannot be established as HKCU-supported; Microsoft docs specify HKLM only; I.3 tested HKCU BHO discovery key and genuine IE did not load the BHO.
- Therefore the desired "genuine IE + BHO auto-discovery + HKCU-only admin-free install" route is not supported by available evidence.

## 11. Confidence level
- High: COM per-user registration works (Windows/HKCR + I.3).
- High: MS primary docs specify HKLM BHO discovery.
- Medium-high: HKCU BHO discovery is not used by IE in tested configuration (I.3 negative), but I.3 was x64-only and EPM was uncontrolled.
- Low: whether some undocumented HKCU discovery path exists on other IE/Windows configs.

## 12. Remaining uncertainties
- Would dual-arch HKCU COM + HKCU BHO key behave differently? (unlikely given HKLM-only docs, but not tested)
- Can HKLM discovery + HKCU COM registration split work? (would still require admin for discovery)
- Runner EPM/integrity state.
- AppContainer readability of per-user DLL path.

## 13. Recommended next action
- Do **not** claim HKCU BHO discovery is supported.
- Do **not** start I.10 repair. 
- If product requirement remains "genuine IE + admin-free": make an explicit architecture decision — this is not supported by available evidence for BHO auto-discovery. 
- If "genuine IE" is required but admin is acceptable: HKLM dual-arch BHO discovery remains the documented path, but EPM/AppContainer compatibility must be resolved first (separately authorized diagnostics).
- Any future HKCU split experiment (HKLM discovery + HKCU COM) would still need admin for discovery and separate explicit authorization; mark **NOT EXECUTED — AWAITING SEPARATE EXPLICIT AUTHORIZATION**.