# Phase 7.5.3I.7 BHO Discovery Root-Cause Report

## Status
**PARTIAL / BLOCKED (evidence-based diagnosis; no single definitive root cause proven).**

No registry writes, no registration, no activation experiments, no policy/security changes performed in this phase.

## 1. Investigation scope
- Reviewed Phase 7.5.3I.3 (HKCU x64) and 7.5.3I.6 (HKLM x64+x86 dual-arch) evidence/artifacts.
- Audited I.6 process-model instrumentation and BHO implementation.
- Compared against known-good Microsoft BHO registrations (I.5).
- Reviewed official Microsoft documentation / reputable references on BHO discovery and add-on policy.
- Evaluated admin-free integration constraints.

## 2. Existing evidence (I.3 / I.6)

### I.3 (HKCU x64, run 51668100443, commit 9b3345d / report 7dfaab3)
- Temp HKCU CLSID+InprocServer32+ThreadingModel + BHO discovery + NoExplorer applied; snapshot/rollback verified.
- x64 COM activation: `CoCreateInstance=0x00000000`, `QI(IObjectWithSite)=0x00000000`.
- Genuine IE (`InternetExplorer.Application`) navigated about:blank + https://example.com.
- IE processes: x64 `iexplore.exe` PID 4500 (module count 86->107) and x86 `IEXPLORE.EXE` PID 4572 (78->115), both `BHO_MODULE_LOADED=False`.
- `%TEMP%\ie_reborn_bho_atl.log` missing. No SetSite/Advise/BeforeNavigate2.
- Rollback OK.

### I.6 (HKLM dual-arch, run 51833274738, commit 20490cb / report c86cc76)
- Corrected x64 DLL SHA256 `1F3CFB4A443A85B1D15EEC6C29C7C2A8F77F6B07D7D8D35243F3537E287C38F8` (0x8664); x86 `F7BAC45721945BFB11E117FAF27E979E7073660CE31754014D17D51DFB1E9810` (0x014C). Exports OK.
- Temp HKLM 64-bit + WOW6432Node CLSID/InprocServer32/ThreadingModel + BHO discovery/NoExplorer=1 applied (6 keys/8 values created, 0 pre-existing changed). Snapshot/rollback verified.
- x64 COM activation: `CoCreateInstance=0x00000000`, `QI(IObjectWithSite)=0x00000000`.
- Genuine IE navigated about:blank + https://example.com.
- IE processes: x64 `iexplore.exe` PID 832 (86->106) and x86 `IEXPLORE.EXE` PID 5288 (78->115), both `BHO_MODULE_LOADED=False`.
- BHO ATL log missing. No SetSite/Advise/BeforeNavigate2.
- Rollback OK (8 values/6 keys removed).

### What this rules out (observed)
- ATL class-factory/object-map defect (fixed in 7.5.3I.2; direct DllGetClassObject/CreateInstance/QI IObjectWithSite S_OK).
- "HKCU-only" as the sole cause (I.6 used HKLM).
- "x64-only" as the sole cause (I.6 registered both views/DLLs).
- Missing basic COM registration for standalone activation (CoCreateInstance S_OK in both experiments).

## 3. Process-model audit (I.6 methodology)

### What I.6 did
- Launched IE via `New-Object -ComObject InternetExplorer.Application`.
- Enumerated all `Get-Process iexplore` before navigation and after navigation.
- For each process: logged PID, path, module count, whether any loaded module name matched `Phase75AtlIeIntegration`, and module names on match.
- Captured `%TEMP%\ie_reborn_bho_atl.log` if present.
- Navigated to `about:blank` then `https://example.com`.

### Gaps / limitations (important)
1. **No process genealogy/integrity/command line**: did not record parent PID, command line (frame vs tab role), integrity level, or AppContainer/EPM context. IE11/LCIE can create frame manager + tab/content processes; EPM can create Low/ AppContainer processes with different token/registry/filesystem views.
2. **No BHO log from DllMain/DllGetClassObject**: `AtlModule.cpp` only forwards to `g_atlModule.*`; no log on DLL_PROCESS_ATTACH or DllGetClassObject. `AtlBho.cpp` logs only on SetSite/callbacks. If IE loaded the DLL but failed before SetSite (or if DLL init crashed), there would be no ATL log. (Module enumeration still did not see the DLL loaded.)
3. **Module enumeration method**: used `Process.Modules` (PowerShell). This can fail for protected/cross-bitness/inaccessible processes; code logs `MODULE_ENUM_ERROR` but neither observed run reported module-enum errors for listed processes.
4. **Timing**: checked "before" and "after" navigation only. A short-lived load/unload would be missed by module snapshot (but would likely leave log trace if SetSite happened; DllMain log would be needed to prove load).
5. **InternetExplorer.Application automation context**: may differ from user-launched IE. Still a genuine IE process path, but policy/feature behavior can differ by launch mode.
6. **Only iexplore processes observed**: 2 processes total in both experiments (one x64 Program Files, one x86 Program Files (x86)). This is consistent with frame+tab split, but role was not confirmed.

### Audit conclusion
I.6 module inspection was sufficient to show the named DLL was not present in the enumerated iexplore processes at the sampled points. It was **not** sufficient to prove "IE never attempted to load it" or to distinguish "never discovered" vs "discovered but rejected before load" vs "loaded in an unobserved process/context then failed before logging". The missing DllMain/DllGetClassObject log is a real diagnostic gap.

## 4. BHO implementation audit (static)

### Confirmed good / fixed
- `AtlModule.cpp`: `OBJECT_ENTRY_AUTO` for `CLSID_RebornBhoAtl` and `CLSID_RebornDocObject` (7.5.3I.2 fix). Exports DllMain/DllCanUnloadNow/DllGetClassObject/DllRegisterServer/DllUnregisterServer. No DllMain logging.
- `AtlBho.h`: `CComObjectRootEx<CComSingleThreadModel>`, `CComCoClass<..., &CLSID_RebornBhoAtl>`, `IObjectWithSiteImpl`, `IDispatch`; `DECLARE_NOT_AGGREGATABLE`, `DECLARE_NO_REGISTRY`; COM map exposes IObjectWithSite + IDispatch + DIID_DWebBrowserEvents2.
- `AtlBho.cpp`: SetSite logs, QIs for IWebBrowser2, calls base IObjectWithSiteImpl::SetSite, connects DWebBrowserEvents2 sink (Advises). BeforeNavigate2 handler filters top-level frame and currently routes to existing NavigationRouter/IPC bridge only when bridge is present; without bridge it logs and does not cancel. Detach/Unadvise on teardown.
- CLSIDs: BHO `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` preserved; DocObject separate.

### Risks / unknowns (not proven as cause)
- **No DllMain/GetClassObject logging**: cannot observe load attempts/failures before SetSite.
- **Runtime dependencies**: DLL links Phase75IpcCore and system libs (advapi32 bcrypt crypt32 ole32 oleaut32 shlwapi uuid). On clean WS2022 runner these are system components; unlikely missing, but not proven by loader trace.
- **C++ static init / CRT**: built by CI (VS2022). No loader-snap/ETW evidence.
- **IObjectWithSite SetSite path**: on SetSite(null) detaches and calls base SetSite(null). On non-null, stores site, finds IWebBrowser2, sets base site, connects sink; returns S_OK even if sink connect fails (logs failure) — this is safe.
- **No category registration / no ProgID / no typelib**: differs from some known-good BHOs but Web Test Recorder had no Implemented Categories and no PreApproved; docs require only COM in-proc server + IObjectWithSite + BHO key.

## 5. IE discovery findings (docs vs observed)

### Documented (Microsoft/reputable refs)
- BHO discovery: IE reads `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects` and loads CLSIDs listed as subkeys (MS KB 179230 archive; MS Learn "Browser Helper Objects: The Browser the Way You Want It", Dino Esposito; MS TechCommunity AskPerf "The Basics of Browser Helper Objects").
- BHO requirements: in-proc COM DLL, implements `IObjectWithSite` (SetSite receives site/IUnknown); IE queries/calls SetSite. (same refs)
- InprocServer32: default DLL path + `ThreadingModel` (Apartment/Both/Free/Neutral). (MS Learn InprocServer32)
- 32/64-bit registration: 32-bit IE uses WOW6432Node views; 64-bit uses 64-bit view; both-architecture support requires both registrations (common practice; observed in known-good samples).
- Add-on management policy "Add-on List" (Policies\Ext): can allow/deny add-ons by CLSID; `RestrictToList` / `ListBox_Support_CLSID` control enforcement. (MS Learn IE11 add-on policy/GPO docs; ADMX policy reference)

### Observed
- Runner has only HKLM-registered MS BHOs (IEToEdge + Web Test Recorder), both x64+WOW6432Node.
- Policies\Ext\CLSID contains only `{1FD49718-1D00-4B19-AF5F-070AF6D5D54C}` (IEToEdge) = "1"; `RestrictToList`/`ListBox_Support_CLSID` absent. Web Test Recorder is registered as BHO but not listed in Ext\CLSID policy — this weakens a simple "allow-list blocks all others" explanation but does not disprove policy influence.
- I.3 HKCU registration: COM activation S_OK, IE did not load. I.6 HKLM dual-arch: COM activation S_OK, IE did not load.
- No DllMain/loader evidence of load attempt.

### Hypotheses (unproven)
- **H1 (policy/environment restriction, medium)**: WS2022 IE11 runner environment may restrict third-party BHO loading (policy/EPM/IE hardening/retired IE state) despite documented BHO mechanism. Evidence: MS BHO works/registered; our BHO never loaded even with HKLM dual-arch correct registration.
- **H2 (discovery location/metadata mismatch, lowered by I.6)**: HKCU or missing arch caused non-discovery. Largely ruled out as sole cause by I.6 HKLM dual-arch.
- **H3 (load attempted but failed before SetSite/log, low-medium)**: DLL load/init failure or integrity/path issue. No module observed; no log. Would need DllMain/loader/ETW evidence.
- **H4 (IE mode/Edge-redirection context, low-medium)**: IEToEdge BHO present/policy-listed; environment may be tuned for Edge redirection. Not proven.

## 6. Known-good BHO comparison (I.5)
- IEToEdge: HKLM dual-arch, ProgID/TypeLib/Programmable/VersionIndependentProgID, Implemented Category `{59FB2056-D625-48D0-A944-1A85B5AB2640}`, NoExplorer="1" (String), PreApproved present, in Ext\CLSID policy allow list.
- Web Test Recorder: HKLM dual-arch, ProgID/TypeLib/Version/VersionIndependentProgID, no Implemented Categories, NoExplorer=1 (DWORD), no PreApproved, **not** in Ext\CLSID policy list.
- ReB0rn (I.6): HKLM dual-arch (temp), InprocServer32+ThreadingModel+NoExplorer present, no ProgID/TypeLib/categories/PreApproved. COM activatable.

Conclusion: ReB0rn's minimal registration matched the essential documented/observed structure (HKLM dual-arch CLSID+InprocServer32+ThreadingModel+BHO key). Missing ProgID/TypeLib/category/PreApproved is not consistently required by the two known-good samples.

## 7. Diagnostic evidence classification

| Failure mode | Evidence | Status |
|---|---|---|
| IE never discovers BHO | No module load/log; registration looked correct in HKLM dual-arch; no discovery proof | Possible |
| IE discovers but rejects BHO | No event/log captured showing rejection; policy state ambiguous | Possible |
| Windows fails to load DLL | No module observed; no loader/ETW/DllMain log | Possible but unproven |
| IE loads DLL but init fails before SetSite | No DllMain/GetClassObject log; module not observed | Unlikely but not disproven |
| BHO loads in different unobserved process | All iexplore processes enumerated pre/post; no module-enum errors | Unlikely |

## 8. Remaining unknowns
- Actual IE BHO load attempt (needs DllMain/GetClassObject logging and/or loader/ETW diagnostics in an authorized disposable run).
- Whether Policies\Ext with absent RestrictToList but present CLSID list enforces blocking for unlisted BHOs on WS2022.
- Whether InternetExplorer.Application automation path affects BHO loading.
- Whether IE on WS2022 runner loads any non-policy-listed third-party BHO at all.
- Integrity-level/temp-path log visibility under EPM.

## 9. Security limitations
- No registry/policy/security setting was changed.
- No new registration/activation experiment was run.
- Evidence is limited to existing artifacts + static audit + docs.
