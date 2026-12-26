# Phase 7.5.3I.9.2 — Evidence Index

## Scope
Read-only investigation. No registry writes/experiments/security changes.

## Primary evidence (I.3 HKCU experiment)
- `Development/Phase753I3/reports/GENUINE_IE_BHO_ACTIVATION_REPORT.md`
- `Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/planned_hkcu_values.json`
- `Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/registry_apply.json`
- `Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/registry_rollback.json`
- `Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/cocreate.txt`
- `Development/Phase753I3/artifacts/51668100443/phase753i1-x64-evidence/ie_test.txt`
- `Development/Phase753I1/scripts/HkcuBhoExperiment.ps1` / `HkcuBhoExperiment.Tests.ps1`
- `Development/Phase753I1/reports/PHASE_7_5_3I_1_FINAL_REPORT.md`

## HKLM/EPM prior evidence
- `Development/Phase753I6/scripts/HklmBhoExperiment.ps1` (HKLM dual-arch scope)
- `Development/Phase753I6/reports/HKLM_DUAL_ARCH_ACTIVATION_REPORT.md`
- `Development/Phase753I9/Rerun/*` (I.9 ETW rerun artifacts)
- `Development/Phase753I9/reports/ETW_DIAGNOSTIC_RERUN_REPORT.md`
- `Development/Phase753I91/reports/BHO_PRELOAD_ELIGIBILITY_INVESTIGATION.md`

## Microsoft / external references
- MSDN (archived): "Browser Helper Objects: The Browser the Way You Want It" — HKLM BHO discovery, COM inproc + IObjectWithSite.
- Microsoft TechCommunity AskPerf: "The Basics of Browser Helper Objects" — HKLM BHO key.
- Microsoft Learn: HKEY_CLASSES_ROOT Key — HKCU\Software\Classes merged with HKLM\Software\Classes (per-user COM).
- Microsoft Learn: Enhanced Protected Mode add-on compatibility / EPM on desktop IE / Supporting EPM — CATID_AppContainerCompatible.
- osquery `ie_extensions.cpp` (inventory reference, not IE behavior proof): checks HKLM and HKCU BHO keys.

## Analysis script (read-only)
- `Development/Phase753I92/scripts/AnalyzeHkcuFeasibility.ps1` — validates I.3/I.9 artifact invariants used in this report.

## Automated test results
- `AnalyzeHkcuFeasibility.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS
