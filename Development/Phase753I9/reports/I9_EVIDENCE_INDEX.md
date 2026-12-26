# Phase 7.5.3I.9 Evidence Index

## Status
Read-only investigation. No new runtime registration/activation experiment executed.

## Source files inspected
- `Development/Phase75/src/atl/AtlModule.cpp` (instrumented DllMain/DllGetClassObject, OBJECT_ENTRY_AUTO)
- `Development/Phase75/src/atl/AtlBho.h` / `AtlBho.cpp` (IObjectWithSite, DWebBrowserEvents2 sink, BeforeNavigate2)
- `Development/Phase75/src/atl/AtlDocObject.cpp` / `AtlIds.h` (separate DocObject CLSID)
- `Development/Phase75/src/atl/Phase75AtlIeIntegration.def` (exports)
- `Development/Phase75/CMakeLists.txt` (Phase75AtlIeIntegration SHARED, Phase75IpcCore linkage)
- `Development/Phase753I6/scripts/HklmBhoExperiment.ps1` / `.Tests.ps1` (I.6-scope HKLM plan/snapshot/rollback)

## Prior reports (evidence)
- `Development/Phase753I6/reports/HKLM_DUAL_ARCH_ACTIVATION_REPORT.md` (run 51833274738, BLOCKED)
- `Development/Phase753I7/reports/BHO_DISCOVERY_ROOT_CAUSE_REPORT.md` (PARTIAL/BLOCKED)
- `Development/Phase753I7/reports/ADMIN_FREE_INTEGRATION_ARCHITECTURE.md`
- `Development/Phase753I8/reports/INSTRUMENTED_BHO_LOADING_REPORT.md` (run 51919023653, PARTIAL/BLOCKED)
- `Development/Phase753I8/reports/IE_INTEGRATION_ARCHITECTURE_UPDATE.md`
- `Development/Phase753I5/reports/KNOWN_GOOD_BHO_REGISTRATION_COMPARISON.md` (run 51803170256)
- `Development/Phase753I4/reports/IE_BHO_DISCOVERY_DIAGNOSTIC_REPORT.md` (runs 51795950631/51796492118)
- `Development/Phase753I3/reports/GENUINE_IE_BHO_ACTIVATION_REPORT.md` (run 51668100443)
- Master report: `PHASE_7_3_FINAL_REPORT.md` Sections 46-54 (branch `phase73d-vega-host`)

## Key workflow runs / hashes
| Item | Value |
|---|---|
| I.8 experiment run | https://github.com/Playerz-4/ie-reborn/actions/runs/51919023653 (failure at diag step; rollback/upload OK) |
| I.8 instrumented build | https://github.com/Playerz-4/ie-reborn/actions/runs/51853645199 (SUCCESS) |
| I.6 HKLM dual-arch run | https://github.com/Playerz-4/ie-reborn/actions/runs/51833274738 (SUCCESS, BHO not loaded) |
| I.3 HKCU run | https://github.com/Playerz-4/ie-reborn/actions/runs/51668100443 (SUCCESS, BHO not loaded) |
| I.2 diag build | https://github.com/Playerz-4/ie-reborn/actions/runs/51666437772 (SUCCESS) |
| I.8 x64 DLL (run 51919023653) | SHA256 `1F3AE0FD9C2892F7C022944C5EC57749D65438976F61F04AFE6DE5D07A00A2E6` (0x8664) |
| I.8 x86 DLL (run 51919023653) | SHA256 `AC0239DD5E1AFF628571EF0F88942149492C961DA635AF92B3543EDEFF6DA413` (0x014C) |
| I.6 x64 DLL | SHA256 `1F3CFB4A443A85B1D15EEC6C29C7C2A8F77F6B07D7D8D35243F3537E287C38F8` (0x8664) |
| I.6 x86 DLL | SHA256 `F7BAC45721945BFB11E117FAF27E979E7073660CE31754014D17D51DFB1E9810` (0x014C) |

## I.8 evidence artifacts (repo)
- `Development/Phase753I8/reports/ie_diag.txt` (process inventory + nav + ETW failure + missing BHO log)
- `Development/Phase753I8/reports/dlls.json`
- `Development/Phase753I8/reports/registry_apply.json`
- `Development/Phase753I8/reports/registry_rollback.json`
- `Development/Phase753I8/reports/registry_snapshot_before.json`
- `Development/Phase753I8/reports/hklm_before.json` / `hklm_after_write.json`
- `Development/Phase753I8/reports/planned_hklm_values.json`

## Diagnostic gap (I.8)
- ETW command used: `logman start IEBHOImageLoad -p Microsoft-Windows-Kernel-Image 0x10 0x4 -ets -o $etl`
- Result: "Element not found" (start) / "Data Collector Set was not found" (stop), no ETL.
- Likely fix (prep only, not executed): use `Microsoft-Windows-Kernel-Process` provider with image-load keyword (`0x40`), e.g. `-p Microsoft-Windows-Kernel-Process 0x40 0x5 -ets`.
- Workflow updated with this prep fix in I.9; no run executed.

## Proposed next experiment (NOT EXECUTED — AWAITING AUTHORIZATION)
- Disposable windows-2022 only; same I.6/I.8 HKLM dual-arch temp registration scope for target CLSID only; fixed ETW (Kernel-Process image-load) + tracerpt export; process/module/log capture; always() rollback + snapshot verification. Requires separate explicit authorization.
