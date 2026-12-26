# Phase 7.5.3I.9.3 — Evidence Index

## Scope
Read-only investigation. No registry writes/experiments/security changes/workflow dispatch.

## Repo evidence inspected
- `Development/Phase75/src/atl/AtlBho.h`, `AtlBho.cpp` — in-process BHO event sink (IObjectWithSite/IWebBrowser2/DWebBrowserEvents2).
- `Development/Phase75/src/ipc/BhoIpcBridge.h`, `BhoIpcBridge.cpp` — authenticated IPC bridge.
- `Development/Phase75/src/router/NavigationRouter.h` (exists; routing baseline).
- `Development/Phase75/src/atl/AtlModule.cpp`, `AtlIds.h` — CLSIDs/registration model.

## Prior phase evidence
- I.3 HKCU: `Development/Phase753I3/reports/GENUINE_IE_BHO_ACTIVATION_REPORT.md`, `.../artifacts/51668100443/phase753i1-x64-evidence/*` (planned_hkcu_values, cocreate S_OK, ie_test no load).
- I.6 HKLM dual-arch: `Development/Phase753I6/reports/HKLM_DUAL_ARCH_ACTIVATION_REPORT.md`, `Development/Phase753I6/scripts/HklmBhoExperiment.ps1`.
- I.8 instrumented: `Development/Phase753I8/reports/INSTRUMENTED_BHO_LOADING_REPORT.md`.
- I.9 rerun: `Development/Phase753I9/Rerun/*`, `Development/Phase753I9/reports/ETW_DIAGNOSTIC_RERUN_REPORT.md`, `ETW_EVIDENCE_INDEX.md`.
- I.9.1: `Development/Phase753I91/reports/BHO_PRELOAD_ELIGIBILITY_INVESTIGATION.md`.
- I.9.2: `Development/Phase753I92/reports/HKCU_BHO_DISCOVERY_FEASIBILITY.md`.

## Microsoft documentation (primary)
- Browser Helper Objects / BHO discovery (HKLM) — MSDN archived "Browser Helper Objects: The Browser the Way You Want It"; MS TechCommunity AskPerf "The Basics of Browser Helper Objects".
- Per-user COM registration — MS Learn "HKEY_CLASSES_ROOT Key" (HKCU\Software\Classes merged).
- Explorer Bars/Band Objects — MS Learn "Create Custom Explorer Bars, Tool Bands, and Desk Bands" (IDeskBand, IObjectWithSite, component categories CATID_InfoBand/CommBand/DeskBand; HKCU Explorer Bars settings/cache note).
- IShellWindows — MS Learn "IShellWindows interface (exdisp.h)" (enumerate Shell windows; Item/get_Count/FindWindowSW).
- IWebBrowser2 — MS Learn "IWebBrowser2 interface (exdisp.h)".
- DWebBrowserEvents2 — MS Learn "DWebBrowserEvents2 interface (exdisp.h)" (BeforeNavigate2, NavigateComplete2, DocumentComplete, NewWindow2/3, OnQuit).
- IURLSearchHook — MS Learn "IURLSearchHook interface (shlobj_core.h)" (URL translation when protocol unknown).
- Enhanced Protected Mode — MS Learn "Enhanced Protected Mode add-on compatibility" / "Enhanced Protected Mode on desktop IE" (AppContainer-compatible category requirement for in-process BHOs/toolbars).
- IE Extensions (buttons/menu) — MS documentation/registry convention: HKCU\Software\Microsoft\Internet Explorer\Extensions / MenuExt (click-invoked commands; not persistent nav sink).

## Analysis script (read-only)
- `Development/Phase753I93/scripts/AnalyzeI93Evidence.ps1` — checks key source/evidence invariants (DWebBrowserEvents2/IWebBrowser2 present, no injection APIs in AtlBho.cpp, I.3 HKCU COM S_OK/no-load evidence).

## Automated test results
- `AnalyzeI93Evidence.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS (see execution log)
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS (see execution log)
