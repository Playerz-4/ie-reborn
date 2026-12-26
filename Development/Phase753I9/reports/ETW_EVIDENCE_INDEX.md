# Phase 7.5.3I.9 ETW Diagnostic Rerun — Evidence Index

## Run
- Workflow: `Phase 7.5.3I.9 ETW BHO loader diagnostics rerun` (`.github/workflows/test-phase753i9-etw-bho-loader-diagnostics.yml`)
- Run URL/ID: https://github.com/Playerz-4/ie-reborn/actions/runs/51923834046
- Feature commit (workflow): `0e5f0e7` (`phase75-ie-integration`)
- Main workflow dispatch copy: `61da427`
- Authorization (exact): `YES_AUTHORIZE_PHASE753I9_ETW_DIAGNOSTIC_RERUN_DISPOSABLE_HKLM_DUAL_ARCH`

## Artifacts (`Development/Phase753I9/Rerun/`)
| File | Description |
|---|---|
| `dlls.json` | x64/x86 DLL paths, SHA-256 hashes, PE machine, export checks |
| `etw_provider_verification.txt` | `logman query providers` + `wevtutil gp Microsoft-Windows-Kernel-Process` output |
| `hklm_before.json` | Read-only target HKLM key/value state before apply (exact reads) |
| `planned_hklm_values.json` | Exact planned I.6-scope HKLM values (target CLSID only) |
| `registry_snapshot_before.json` | Pre-write snapshot used for rollback |
| `registry_apply.json` | Apply result (6 keys/8 values created, 0 changed) |
| `hklm_after_write.json` | Exact HKLM values after apply |
| `ie_diag.txt` | ETW start/stop RC/output, process snapshots, navigation results, ATL log status, tracerpt status |
| `imageload.etl` | Raw ETW kernel-process image-load trace (131072 bytes) |
| `imageload_tracerpt.txt` | tracerpt decoded output |
| `imageload_tracerpt.csv` | tracerpt CSV decoded output (image paths in User Data) |
| `imageload_summary.txt` | tracerpt summary (382 ImageLoad, 73 ImageUnload) |
| `registry_rollback.json` | Rollback result (Ok=true, removed 8 values/6 keys, 0 errors) |

## Key evidence points
- ETW start/stop RC=0; ETL non-empty and decoded.
- IE PIDs: x64 frame 3716 (0xE84), x86 tab 5668 (0x1624). Image-load events in trace: 142 / 163.
- `Phase75AtlIeIntegration` / `ie_reborn` matches in trace: 0.
- BHO ATL log missing; module snapshots show BHO not loaded.
- Rollback verified OK. Post-rollback comparison step passed.
