# Phase 7.5.3I.5 Known-Good BHO Registration Comparison (Read-Only)

## Status
**READ-ONLY COMPARISON COMPLETE.** No registry writes, no registration/unregistration, no activation experiment, no policy/security changes.

## Evidence
- Run 51803170256 (read-only, disposable windows-2022): `known_good_bho.json`, `ext_policies.json`
- Prior: 7.5.3I.4 runs 51795950631 / 51796492118; 7.5.3I.3 run 51668100443 (HKCU ATL BHO activation, BLOCKED)

## 1. Known-good Microsoft BHO registrations (observed)

### A) `{1FD49718-1D00-4B19-AF5F-070AF6D5D54C}` (IEToEdge BHO)
- **HKLM 64-bit CLSID**: default `IEToEdge BHO`; children: Implemented Categories, InprocServer32, ProgID, Programmable, TypeLib, VersionIndependentProgID.
  - InprocServer32 default: `C:\Program Files (x86)\Microsoft\Edge\Application\159.0.4402.55\BHO\ie_to_edge_bho_64.dll` (String)
  - ThreadingModel: `Apartment` (String)
  - Implemented Categories: `{59FB2056-D625-48D0-A944-1A85B5AB2640}` present (empty key)
- **HKLM WOW6432Node CLSID**: same structure; InprocServer32 default: `...\BHO\ie_to_edge_bho.dll` (32-bit DLL), ThreadingModel `Apartment`; same category.
- **BHO discovery** (HKLM 64-bit + WOW6432Node `...\Explorer\Browser Helper Objects\{...}`): exists; default `IEToEdge BHO`; `NoExplorer`=`1` (**String**).
- **PreApproved**: HKLM 64-bit + WOW6432Node Ext\PreApproved key exists (empty).
- **Ext\Settings**: HKCU/HKLM absent.

### B) `{3a32fd34-86aa-4d17-9d15-ee069d53f9dc}` (Microsoft Web Test Recorder 17.0 Helper)
- **HKLM 64-bit CLSID**: default `Microsoft Web Test Recorder 17.0 Helper`; children: InprocServer32, ProgID, TypeLib, Version, VersionIndependentProgID.
  - InprocServer32 default: `C:\Program Files (x86)\Common Files\Microsoft Shared\WebTestRecorder17\Microsoft.VisualStudio.QualityTools.RecorderBarBHO100.x64.dll`
  - ThreadingModel: `Apartment`
  - **No Implemented Categories**.
- **HKLM WOW6432Node CLSID**: same; 32-bit DLL `Microsoft.VisualStudio.QualityTools.RecorderBarBHO100.dll`.
- **BHO discovery** (HKLM 64-bit + WOW6432Node): exists; `NoExplorer`=`1` (**DWORD**); no default value.
- **PreApproved**: absent.
- **Ext\Settings**: absent.

## 2. Architecture-specific findings
- Both known-good BHOs are registered for **both** architectures: 64-bit HKLM CLSID/InprocServer32/BHO discovery and WOW6432Node equivalents, with architecture-appropriate DLLs.
- 7.5.3I.3 observed both x64 `iexplore.exe` (frame) and x86 `IEXPLORE.EXE` processes. A 64-bit-only registration cannot be loaded by x86 IE.
- ReB0rn 7.5.3I.3 test registered only an x64 DLL and only in HKCU (per-user) locations.

## 3. COM category findings
- IEToEdge BHO has Implemented Category `{59FB2056-D625-48D0-A944-1A85B5AB2640}`. Web Test Recorder does not. Therefore this category is **not consistently required** for all BHO registrations on this runner (observation).
- ReB0rn ATL BHO has no Implemented Categories registration (same as Web Test Recorder).

## 4. Extension policy findings (read-only)
- `HKLM\...\Policies\Ext` exists (empty values) with child `CLSID`; `HKCU\...\Policies\Ext` absent.
- `HKLM\...\Policies\Ext\CLSID` (64-bit and WOW6432Node) contains only `{1FD49718-1D00-4B19-AF5F-070AF6D5D54C} = "1"` (String).
- `RestrictToList`: **absent** (not present in Policies\Ext values). `ListBox_Support_CLSID`: **absent**. `IgnoreFrameApprovalCheck`: **absent**.
- HKLM IE Main policy: `DisableFirstRunCustomize=1` only.
- Important observation: Web Test Recorder BHO is registered in HKLM BHO discovery but is **not** listed in Policies\Ext\CLSID. This weakens (does not disprove) the hypothesis that the CLSID allow-list alone blocked ReB0rn.

## 5. Comparison with ReB0rn (7.5.3I.3 intended/actual registration)

| Aspect | Known-good (observed) | ReB0rn 7.5.3I.3 |
|---|---|---|
| BHO discovery location | HKLM (64-bit + WOW6432Node) | HKCU only |
| CLSID registration location | HKLM (64-bit + WOW6432Node) | HKCU only |
| Architecture coverage | both x64 and x86 DLLs/views | x64 only |
| InprocServer32 + ThreadingModel | Present, Apartment | Present, Apartment |
| COM object works standalone | (MS binaries) | Yes (CoCreateInstance S_OK, QI IObjectWithSite S_OK) |
| IObjectWithSite | (expected) | Yes (QI S_OK) |
| NoExplorer | Present (String "1" or DWORD 1) | Present (DWORD 1) |
| PreApproved | IEToEdge yes (HKLM both views); WebTestRecorder no | HKCU key-only (created/rolled back) |
| Implemented Categories | IEToEdge yes; WebTestRecorder no | No |
| ProgID/TypeLib | Present | No (not required by basic BHO docs) |

## 6. Official documentation references (vs observations)
- Microsoft Learn "Browser Helper Objects: The Browser the Way You Want It" (Dino Esposito, archived): BHO is COM in-process server; IE looks up `Browser Helper Objects` key and loads listed CLSIDs; must implement IObjectWithSite. Registration example shows **HKLM** `...\Explorer\Browser Helper Objects` with ForceRemove CLSID subkey. (https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa753620(v=vs.85))
- Microsoft TechCommunity "The Basics of Browser Helper Objects" (AskPerf): IE reads `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects`; CLSID listed as subkey. (https://techcommunity.microsoft.com/blog/askperf/the-basics-of-browser-helper-objects/372599)
- Microsoft KB 179230 (archive): HKLM BHO key; in-proc DLL; implements IObjectWithSite; SetSite receives IUnknown. (https://mskb.pkisolutions.com/kb/179230)
- Microsoft Learn "InprocServer32": InprocServer32 path + ThreadingModel (Apartment/Both/Free/Neutral). (https://learn.microsoft.com/en-us/windows/win32/com/inprocserver32)
- Microsoft Learn "Writing Stable Browser Extensions": apartment threading recommended. (https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa753617(v=vs.85))

Observation vs docs: docs consistently show **HKLM** BHO discovery. The observed working BHOs on this runner are HKLM and dual-architecture. HKCU behavior is not confirmed by these docs and not evidenced on this runner.

## 7. Most likely explanation (confidence)
**Medium confidence: IE on this Windows Server 2022 runner did not discover/load ReB0rn because registration was HKCU-only and x64-only, while the runner's working BHO baseline and Microsoft docs use HKLM BHO discovery with both 64-bit and WOW6432Node registrations.**

Supporting evidence:
- ReB0rn COM activation succeeded (class factory/COM registration OK).
- No DLL load/log in either IE process.
- No HKCU BHO container exists on clean runner; known-good BHOs are HKLM-only and dual-arch.
- Official docs specify HKLM BHO discovery.

Lower-confidence / not ruled out:
- Extension policy/allow-list interaction (RestrictToList absent, but Policies\Ext\CLSID list exists and is selective).
- IE frame/tab process bitness requiring matching x86 registration.
- IE11/Windows Server 2022 specific hardening/EPM behavior.

## 8. Remaining unknowns
- Whether IE11 on this runner enumerates HKCU BHO discovery at all.
- Whether RestrictToList/ListBox_Support_CLSID semantics apply when values are absent.
- Whether Web Test Recorder BHO is actually loaded by IE on this runner.
- Whether corrected ATL DLL + HKLM dual-arch registration would be discovered/loaded.

## 9. Recommended next diagnostic step
1. Read-only: capture Policies\Ext full values (all names) and confirm RestrictToList/ListBox_Support_CLSID absence; capture CLSID registration details for the policy-listed IEToEdge BHO categories meaning (documentation only).
2. If separately explicitly authorized (new scope): run a disposable-runner experiment with **HKLM 64-bit + WOW6432Node** BHO+CLSID registration for the corrected ATL DLL (both x64 and x86 DLL builds), full snapshot/rollback, no policy changes. Do not perform without explicit authorization.

## Restrictions respected
Read-only only. No HKCU/HKLM writes. No registration/unregistration. No activation experiment. No policy/PM/EPM/Defender/ASR/UAC changes. No local laptop changes. No Jade GPL code.
