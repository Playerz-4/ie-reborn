# Phase 7.5.3I.9.1 — Evidence Index

## Scope
Read-only investigation. No registry writes, no registration/activation experiments, no policy/security changes.

## I.9 rerun artifacts (primary)
- `Development/Phase753I9/Rerun/ie_diag.txt` — process inventory, navigation, ETW start/stop RC, ATL log missing.
- `Development/Phase753I9/Rerun/imageload.etl` — raw ETW trace.
- `Development/Phase753I9/Rerun/imageload_summary.txt` — 382 ImageLoad / 73 ImageUnload / 0 lost.
- `Development/Phase753I9/Rerun/imageload_tracerpt.csv` / `.txt` — decoded events (image paths in User Data).
- `Development/Phase753I9/Rerun/dlls.json` — tested DLL hashes/arch.
- `Development/Phase753I9/Rerun/hklm_before.json`, `hklm_after_write.json`, `planned_hklm_values.json` — target CLSID registration scope/state.
- `Development/Phase753I9/Rerun/registry_apply.json`, `registry_rollback.json`, `registry_snapshot_before.json` — apply/rollback evidence.
- `Development/Phase753I9/Rerun/etw_provider_verification.txt` — provider metadata.

## Prior reports/artifacts
- `Development/Phase753I9/reports/ETW_DIAGNOSTIC_RERUN_REPORT.md`, `ETW_EVIDENCE_INDEX.md`
- `Development/Phase753I9/reports/BHO_ROOT_CAUSE_INVESTIGATION.md`, `I9_EVIDENCE_INDEX.md`
- `Development/Phase753I8/reports/INSTRUMENTED_BHO_LOADING_REPORT.md`
- `Development/Phase753I6/reports/HKLM_DUAL_ARCH_ACTIVATION_REPORT.md`
- `Development/Phase753I5/reports/KNOWN_GOOD_BHO_REGISTRATION_COMPARISON.md` (known-good BHO categories/policies)
- `Development/Phase753I4/reports/IE_BHO_DISCOVERY_DIAGNOSTIC_REPORT.md` (runner baseline policy/extension settings)

## Source inspected
- `Development/Phase75/src/atl/AtlModule.cpp` (instrumentation/object map/exports)
- `Development/Phase75/src/atl/AtlBho.h`, `AtlBho.cpp` (IObjectWithSite/SetSite/sink)
- `Development/Phase75/src/atl/AtlIds.h` (target CLSIDs)
- `Development/Phase75/src/atl/Phase75AtlIeIntegration.def`
- `Development/Phase753I6/scripts/HklmBhoExperiment.ps1` (exact registration scope)

## Documentation (authoritative)
- Microsoft Learn (archived): Browser Helper Objects: The Browser the Way You Want It — BHO discovery key HKLM\...\Browser Helper Objects, COM in-proc, IObjectWithSite.
- Microsoft TechCommunity AskPerf: The Basics of Browser Helper Objects.
- Microsoft Learn: Enhanced Protected Mode add-on compatibility (incompatible BHOs not loaded when EPM enabled).
- Microsoft Learn: Enhanced Protected Mode on desktop IE (AppContainer-compatible flag/category required for BHO/toolbar load).
- Microsoft Learn: Supporting enhanced protected mode (EPM) — CATID_AppContainerCompatible `{59fb2056-d625-48d0-a944-1a85b5ab2640}`.
- Microsoft Learn: InternetExplorer Policy CSP / IE11 GPO Add-on List + RestrictToList.
- Geoff Chappell: CoInternetExtensionAllowed (RestrictToList behavior reference).

## Analysis scripts (read-only)
- `Development/Phase753I91/scripts/AnalyzeI9RerunEvidence.ps1` — validates I.9 rerun artifact invariants (ETW counts, PID presence, no DLL match, rollback). No writes.

## Test results
- `AnalyzeI9RerunEvidence.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS (existing)
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS (existing)
