# Phase 7.5.3I.9 — BHO Root-Cause Investigation

## Status
**INCONCLUSIVE (evidence-strengthened). Root cause NOT definitively proven.**

No registry writes, no policy/security changes, no new registration/activation experiments performed. No `--no-sandbox`. No Original/C2/C3 changes.

## 1. Executive summary
- Prior experiments (I.3 HKCU x64, I.6 HKLM x64+x86 dual-arch, I.8 instrumented + HKLM dual-arch) all showed: COM activation/`IObjectWithSite` S_OK, but **genuine IE11 never loaded the ReB0rn DLL** (no module presence, no DllMain log, no DllGetClassObject/SetSite/Advise/BeforeNavigate2). Rollbacks verified.
- I.8 added DllMain/DllGetClassObject instrumentation and a process inventory; it still observed no load. ETW image-load tracing failed to start (`logman` "Element not found"), so no loader-level ETL exists.
- **Most supported classification:** **A/D boundary unresolved — likely discovery/gating failure before DLL load (IE never attempted/was prevented from loading), but not definitively proven.** A COM activation failure after load is contradicted by missing DllMain/module evidence. A BHO init failure after SetSite is contradicted. A loader/init failure before DllMain remains possible but unobserved.
- **Root cause identified:** **No (not definitive).** Confidence in "DLL was not loaded in observed IE processes": high. Confidence in exact reason: low-medium.

## 2. Previous findings recap (verified)
| Phase | What was tested | Result |
|---|---|---|
| I.2 (`0b5b043`/`1a9a178`) | ATL object map | Fixed: `OBJECT_ENTRY_AUTO` for BHO+DocObject. Direct COM S_OK. |
| I.3 (run 51668100443) | HKCU x64 temp registration, genuine IE | COM S_OK, QI(IObjectWithSite) S_OK; IE x64+x86 no module/log/callbacks. Rollback OK. |
| I.5 (run 51803170256) | Known-good MS BHO comparison | MS BHOs are HKLM dual-arch; IEToEdge has category+PreApproved+policy CLSID entry; Web Test Recorder has neither category nor PreApproved and not in Policies\Ext\CLSID. |
| I.6 (run 51833274738) | HKLM x64+WOW6432 temp registration | COM S_OK, QI S_OK; IE x64+x86 no module/log/callbacks. Rollback OK. |
| I.7 (`2daa8ae`) | Read-only audit | Process-model/diagnostic gaps identified; no definitive cause. |
| I.8 (run 51919023653) | Instrumented DllMain/GetClassObject + process inventory | Same no-load result; ETW not captured ("Element not found"); rollback OK. |

## 3. Repository / artifact verification
- Branch: `phase75-ie-integration` @ `647e3bc` (clean except local untracked `Development/*/artifacts/`).
- I.8 reports exist: `Development/Phase753I8/reports/INSTRUMENTED_BHO_LOADING_REPORT.md`, `IE_INTEGRATION_ARCHITECTURE_UPDATE.md`, plus evidence JSON/TXT.
- I.8 workflow exists and is valid YAML (`.github/workflows/test-phase753i8-bho-loader-diagnostics.yml`, 15658 bytes, workflow_dispatch + exact gate `YES_AUTHORIZE_PHASE753I8_DISPOSABLE_BHO_DIAGNOSTICS`, I.6-scope HKLM target-only registration, always() rollback).
- I.8 run evidence (51919023653): x64 DLL `1F3AE0FD9C2892F7C022944C5EC57749D65438976F61F04AFE6DE5D07A00A2E6` (0x8664), x86 `AC0239DD5E1AFF628571EF0F88942149492C961DA635AF92B3543EDEFF6DA413` (0x014C). Exports present. Registration/rollback verified.
- I.8 binary hashes differ from I.6 hashes (expected: I.8 rebuilt after AtlModule instrumentation change).
- No x86/x64 artifact mismatch observed (both built/hashed/registered by arch in workflow).

## 4. Expected IE BHO loading sequence (documented model)
1. IE enumerates BHO CLSIDs under `HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects` (and WOW6432Node for 32-bit IE) (MS KB 179230; MS Learn BHO article; AskPerf BHO basics).
2. For each CLSID, COM resolves in-proc server (`HKCR\CLSID\{...}\InprocServer32`, ThreadingModel) and loads DLL.
3. IE calls `DllGetClassObject` / creates object and queries `IObjectWithSite`.
4. IE calls `SetSite(site)`. BHO may then connect `DWebBrowserEvents2`.
5. Before navigation, BHO receives `BeforeNavigate2` (if connected).

Observed vs expected: step 1-2 not evidenced (no module/log/ETW). Step 3-5 not reached.

## 5. Discovery investigation
- **Registry locations used by plan (I.6/I.8):** HKLM 64-bit `Classes\CLSID\{CLSID}` + InprocServer32 + `Browser Helper Objects\{CLSID}`; HKLM WOW6432Node equivalents. This matches documented HKLM BHO discovery and known-good MS samples.
- **I.5 baseline:** only two MS BHOs in HKLM 64+WOW6432Node BHO keys; no HKCU BHO container. Policies\Ext\CLSID contained only IEToEdge CLSID=`1`; `RestrictToList`/`ListBox_Support_CLSID` absent (ambiguous). Web Test Recorder was registered but not listed in Policies\Ext\CLSID.
- **NoExplorer=1** (DWORD) was set — consistent with "BHO, not shell extension" usage.
- **Missing metadata vs MS samples:** no ProgID/TypeLib/VersionIndependentProgID/Implemented Categories. Known-good Web Test Recorder also lacked category and PreApproved; both had ProgID/TypeLib. Core BHO docs do not require ProgID/TypeLib/category.
- **HKCU:** not a documented BHO discovery location; I.3 HKCU attempt did not load. Not supported by available evidence.

Hypothesis (unproven): IE may skip unlisted/unknown add-ons due to WS2022 IE hardening / add-on policy behavior / first-run/ESC defaults not fully captured. Evidence insufficient.

## 6. Process architecture investigation
- I.8 observed: x64 frame `C:\Program Files\Internet Explorer\iexplore.exe` PID 4952 (ppid 996, `-Embedding`) and x86 tab `C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE` PID 4856 (ppid 4952, `SCODEF:... CREDAT:...`). Both navigated.
- DLLs: x64 PE (0x8664) registered in 64-bit view; x86 PE (0x014c) registered in WOW6432Node view. Correct mapping.
- No module named `Phase75AtlIeIntegration` observed in either process at any snapshot. No module-enum errors.
- Gap: no integrity level/AppContainer/EPM token context; no command-line analysis beyond capture; no confirmation from inside process.

## 7. COM / ATL investigation
- `AtlModule.cpp`: `OBJECT_ENTRY_AUTO` maps BHO CLSID and DocObject CLSID (I.2 fix). Exports DllMain/DllCanUnloadNow/DllGetClassObject/DllRegisterServer/DllUnregisterServer (`.def` PRIVATE). DllGetClassObject delegates to `CAtlDllModuleT` then logs CLSID/IID/HRESULT.
- `AtlBho.h`: `CComObjectRootEx<CComSingleThreadModel>`, `CComCoClass` with `CLSID_RebornBhoAtl`, `IObjectWithSiteImpl`, `IDispatch`; COM map includes IObjectWithSite, IDispatch, DIID_DWebBrowserEvents2.
- `AtlBho.cpp`: SetSite logs, gets IWebBrowser2, stores browser, calls base SetSite, connects DWebBrowserEvents2 sink; returns S_OK even if sink advise fails (logs). BeforeNavigate2 filters top-level and only cancels/routes when IPC bridge present.
- DllMain instrumentation (I.8): logs PROCESS_ATTACH/DETACH via Win32 CreateFile/WriteFile to `%TEMP%\ie_reborn_bho_atl.log` (or `C:\Windows\Temp` fallback). Minimal fixed buffers. Risk: file I/O under loader lock is non-ideal but much safer than prior iostream; still not zero-risk.
- No evidence of COM activation failure in IE (no DllMain, no DllGetClassObject). Standalone COM activation previously S_OK.

## 8. DLL loading investigation
- Static: DLL links `Phase75IpcCore` + system libs (advapi32,bcrypt,crypt32,ole32,oleaut32,shlwapi,uuid). Built on same GH runner image (VS2022 toolchain). No custom non-system DLL deps apparent.
- Runtime: no LoadLibrary/loader trace captured. No module presence. No DllMain log.
- Possible but unproven: DLL load attempted and failed before DllMain (missing dependency, loader-lock issue in DllMain logging, path/ACL, policy block at load). Counterevidence: same runner family built it; module not observed; no crash evidence collected.

## 9. ETW / diagnostic tooling investigation
- I.8 command: `logman start IEBHOImageLoad -p Microsoft-Windows-Kernel-Image 0x10 0x4 -ets -o $etl`
- Observed: start -> `Error: Element not found.`; stop -> `Data Collector Set was not found.`; ETL missing.
- Diagnosis (probable): provider friendly name `Microsoft-Windows-Kernel-Image` was not resolvable by logman in this context. For image-load events, the documented/commonly used provider is `Microsoft-Windows-Kernel-Process` with keyword `0x40` (WINEVENT_KEYWORD_IMAGE) (and optionally `0x10` for process). Alternatively use provider GUID `{22FB2CD6-0E7B-422B-A0C7-2FAD1FD0E716}`. This is a diagnostic command issue, **not** evidence of no image load.
- Fix (not executed): `logman start IEBHOImageLoad -p Microsoft-Windows-Kernel-Process 0x50 0x5 -ets -o <path>.etl` (process+image) or `-p Microsoft-Windows-Kernel-Process 0x40 -ets ...`; parse with `tracerpt`/`Get-WinEvent`/ETW tools. Requires separate authorized disposable-runner run to collect evidence.
- Other limitation: module snapshot (`Process.Modules`) is best-effort but was the only working signal; it saw counts and no target DLL.

## 10. Microsoft BHO comparison
- IEToEdge: HKLM 64+WOW6432, Apartment, ProgID/TypeLib/VersionIndependentProgID/Programmable, category `{59FB2056-D625-48D0-A944-1A85B5AB2640}`, NoExplorer="1" String, PreApproved present, listed in Policies\Ext\CLSID.
- Web Test Recorder: HKLM 64+WOW6432, Apartment, ProgID/TypeLib/Version/VersionIndependentProgID, no category, NoExplorer=1 DWORD, no PreApproved, **not** in Policies\Ext\CLSID.
- ReB0rn: HKLM 64+WOW6432 (I.6/I.8 temp), Apartment, no ProgID/TypeLib/category/PreApproved/Policies listing.

Meaningful difference candidates (unproven): Policies\Ext\CLSID listing (but Web Test Recorder not listed either), ProgID/TypeLib presence, IE/Windows add-on hardening for unknown third-party BHOs. Non-candidates: category/PreApproved (not consistent).

## 11. Hypotheses tested and results
| Hypothesis | Test/evidence | Result |
|---|---|---|
| ATL object-map/class factory bug | I.2 fix + COM S_OK in I.3/I.6 | Rejected as sole cause |
| HKCU-only registration | I.6 HKLM dual-arch | Rejected as sole cause |
| x64-only registration | I.6 dual-arch x64+x86 | Rejected as sole cause |
| DLL not activatable by COM | CoCreateInstance + QI(IObjectWithSite) S_OK | Rejected |
| DLL not loaded in observed IE processes | I.8 process snapshots + missing DllMain log | Supported (high) |
| IE never attempted load (discovery/policy/gating) | No load evidence; ETW missing | Plausible, unproven |
| Loader rejected before DllMain | No ETW; no DllMain; no module | Possible, unproven |
| Wrong process inspected | Both x64 frame and x86 tab observed | Rejected |
| ETW proved no load | logman failed | Rejected (instrumentation failure) |

## 12. Root-cause classification
**Primary: H. Inconclusive (bounded).**
- **Most supported sub-classification:** A. Discovery/gating failure (IE did not attempt to load the DLL) — *low/medium confidence, not proven*.
- **Not ruled out:** E. DLL loading/initialization failure before DllMain/log — *low confidence, no evidence*.
- **Ruled out by evidence:** C as sole cause (arch/views were correct in I.6/I.8); D after load (no DllMain/GetClassObject); F after object creation (no SetSite).

## 13. Confidence and unresolved questions
- Confidence high: ReB0rn BHO DLL was not loaded in observed IE processes during I.8.
- Confidence medium: registration/discovery locations and arch mapping were correct for basic BHO discovery.
- Confidence low: exact gate (policy, IE hardening, add-on manager, ESC/zone, COM category metadata, ProgID, loader rejection).
- Unresolved: Did IE enumerate the BHO key? Did loader attempt LoadLibrary? Was there an access/policy denial? Would ETW (Kernel-Process 0x40) show image-load attempt? Does WS2022 IE load any non-MS third-party BHO under same conditions?

## 14. Architecture recommendation
- Do **not** claim BHO problem fixed. Do **not** claim CEF-inside-genuine-IE.
- Genuine IE BHO path remains **unproven** and currently **not admin-free** (HKLM is documented; HKCU unproven). Even with HKLM dual-arch, load not observed.
- If admin-free product is mandatory: prefer **per-user standalone IE Reborn host** (separate product shape) while preserving security constraints.
- If continuing BHO investigation: first fix ETW (Kernel-Process image-load) and obtain loader-level evidence in a separately authorized disposable-runner experiment; optionally compare with a known-good test BHO load trace (read-only/authorized).

## 15. Exact next steps (proposed, NOT authorized)
1. **Code/workflow (no registry):** patch I.8/I.9 workflow ETW command to `-p Microsoft-Windows-Kernel-Process 0x50 0x5 -ets` (or 0x40), add `tracerpt` summary/export, keep all guards/rollback. (safe prep)
2. **Separately authorized disposable run:** rerun instrumented HKLM dual-arch temp registration + IE + fixed ETW trace; collect ETL + tracerpt CSV. Exact scope same as I.8 plus ETW fix. **NOT EXECUTED — AWAITING AUTHORIZATION**.
3. **Read-only:** on runner, capture Add-on Manager state / IE ESC / zone policies / whether IE loads IEToEdge BHO module (for comparison) without changing settings.
4. Only after loader evidence identifies stage: target fix.

## Evidence supporting conclusion
- I.3/I.6/I.8 reports and artifacts (COM S_OK; no module/log/callbacks; rollback OK).
- I.5 known-good comparison.
- I.8 process inventory: x64 frame + x86 tab observed, navigated, no target module.
- Missing DllMain log in I.8 despite instrumentation.
- ETW command failure (`Element not found`) explains missing ETL.
