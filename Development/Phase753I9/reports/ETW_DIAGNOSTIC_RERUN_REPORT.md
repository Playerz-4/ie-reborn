# Phase 7.5.3I.9 — ETW Diagnostic Rerun Report

## 1. Executive summary
**Outcome E — No ReB0rn DLL image-load event observed (ETW verified/captured/decoded).**

The corrected ETW session (`Microsoft-Windows-Kernel-Process`, image-load keyword `0x40`, level `0x4`) started and stopped successfully (RC=0), captured a non-empty ETL (131072 bytes, 382 ImageLoad + 73 ImageUnload events), and was decoded by `tracerpt`. The trace contained image-load events for both observed genuine IE processes (x64 frame PID 3716: 142 events; x86 tab PID 5668: 163 events), including normal DLLs (e.g. iexplore.exe, ntdll.dll, ExplorerFrame.dll). **Zero image-load/unload events referenced `Phase75AtlIeIntegration` or `ie_reborn`**. The instrumented ATL log was missing (no DllMain/GetClassObject/SetSite/Advise/BeforeNavigate2). Process module snapshots also showed no target module in either IE process at any snapshot.

This is strong loader-level evidence that the ReB0rn BHO DLL was **not loaded** into the observed genuine IE processes during the controlled test. It does **not** by itself prove whether IE attempted BHO discovery and was blocked before load, or never enumerated the CLSID.

**BHO problem is NOT fixed. No CEF-inside-genuine-IE / IE-originated authenticated IPC demonstrated. I.10 not started.**

## 2. Authorization record
- Exact authorization received: `YES_AUTHORIZE_PHASE753I9_ETW_DIAGNOSTIC_RERUN_DISPOSABLE_HKLM_DUAL_ARCH`
- Scope respected: **Yes**. Disposable GitHub-hosted `windows-2022` only. Temporary HKLM 64-bit + WOW6432Node registration for target CLSID only (`{D7A4B8C1-6D31-4F2A-9E55-100000000001}`), I.6 scope (CLSID/InprocServer32/ThreadingModel + BHO discovery/NoExplorer). No HKCU, no DocObject, no PreApproved/Flags/Policies/PM-EPM/Defender/ASR/UAC/security changes. No local machine changes.

## 3. Runner / workflow
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51923834046
- Workflow: `.github/workflows/test-phase753i9-etw-bho-loader-diagnostics.yml`
- Feature commit: `0e5f0e7` (`phase75-ie-integration`). Main workflow copy: `61da427` (dispatch only). Master report branch unchanged by this run.
- Runner: GitHub-hosted Windows Server 2022 (disposable).

## 4. Build details and binary hashes
Built from verified instrumented source (`AtlModule.cpp` with DllMain/DllGetClassObject Win32 logging; `OBJECT_ENTRY_AUTO`).

| Arch | SHA-256 | Machine | Exports |
|---|---|---:|---|
| x64 | `E5FB0092611832266C8EF3DBDC667253BF7D8BDE2E77A46B4A97774BBA9D04FC` | 0x8664 | DllGetClassObject/CanUnloadNow/RegisterServer/UnregisterServer OK |
| x86 | `24022D91D998620423A1E3067A7F206BB604F270655D3C4BA053C918693F71D2` | 0x014C | OK |

## 5. ETW provider verification
- Provider: `Microsoft-Windows-Kernel-Process` (`{22FB2CD6-0E7B-422B-A0C7-2FAD1FD0E716}`) (confirmed in run artifact `etw_provider_verification.txt` and local preflight).
- Keyword used: `0x40` (`WINEVENT_KEYWORD_IMAGE`). Level: `0x4` (`win:Informational`).
- Command: `logman start IEBHOImageLoad -p Microsoft-Windows-Kernel-Process 0x40 0x4 -ets -o build/phase753i9-evidence/imageload.etl`
- Start: `RC=0`, `The command completed successfully.`
- Stop: `RC=0`, `The command completed successfully.`
- ETL: present, 131072 bytes. Decoded by `tracerpt` to CSV/TXT + summary.

## 6. Tracing / navigation results
Controlled navigation (all observed):
- `about:blank` navigated.
- Local loopback `http://127.0.0.1:54972/` navigated; `LOCAL_REQUEST_SERVED=YES`.
- `https://example.com` navigated.

## 7. IE process identities
| Role | PID | Arch | PPID | Path | Command line |
|---|---:|---|---:|---|---|
| Frame (x64) | 3716 | x64 | 992 | `C:\Program Files\Internet Explorer\iexplore.exe` | `"C:\Program Files\Internet Explorer\iexplore.exe" -Embedding` |
| Tab/content (x86) | 5668 | x86 | 3716 | `C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE` | `"C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE" SCODEF:3716 CREDAT:17410 /prefetch:2` |

Snapshots: before-launch (0 IE procs), after-launch/about:blank/loopback/navigation (both present), after-quit (x64 frame remained).

## 8. Image-load event analysis
- ETL total: 382 ImageLoad + 73 ImageUnload events (summary). No events lost.
- IE PID image-load events (by PID in CSV): **3716 = 142**, **5668 = 163**.
- Sample decoded image paths for IE PIDs include normal modules (`iexplore.exe`, `ntdll.dll`, `ExplorerFrame.dll`, etc.), confirming meaningful capture for the actual IE processes.
- Search for `Phase75AtlIeIntegration`: **0** matches. `ie_reborn`: **0** matches. `Phase753I9` appears only as ETL path header.
- **No ReB0rn DLL image-load event observed.**

## 9. ATL logging / BHO lifecycle
- `%TEMP%\ie_reborn_bho_atl.log`: **MISSING**.
- DllMain PROCESS_ATTACH/DETACH: not observed.
- DllGetClassObject: not observed.
- SetSite: not observed.
- Advise: not observed.
- BeforeNavigate2: not observed.

## 10. Outcome classification
**Outcome E — No ReB0rn DLL image-load event observed.**

Justification: ETW provider verified; session started/stopped RC=0; ETL captured and decoded; baseline image-load activity visible for both target IE PIDs; correct instrumented binaries built/hashed/registered; process identities and controlled navigations verified. No target DLL image-load event found; no module presence; no ATL log.

## 11. What the evidence proves / does not prove
**Proves (high confidence):**
- The corrected ETW configuration worked on Windows Server 2022 for image-load capture.
- Genuine IE x64 frame and x86 tab processes ran and navigated the controlled pages.
- The ReB0rn BHO DLL was not loaded into either observed IE process during the traced window.

**Does NOT prove:**
- That IE never attempted BHO discovery/COM activation internally.
- The exact reason IE did not load it (policy/add-on gating, discovery enumeration decision, integrity/EPM/compatibility gate, etc.).
- That no other unobserved process context was relevant (evidence is strong for the observed IE frame/tab processes).

## 12. Rollback verification
- Snapshot captured before write: `registry_snapshot_before.json`.
- Apply: 6 keys/8 values created, 0 changed (`registry_apply.json`).
- Rollback: `Ok=true`, removed 8 values / 6 keys, restored 0, errors 0, skipped none problematic (`registry_rollback.json`).
- Post-rollback snapshot comparison: workflow step succeeded (no mismatch failure). **Registry state restored.**

## 13. Remaining uncertainties / next recommended action
- Root cause remains unresolved at the "why IE chose not to load" level. Loader-level "not loaded" is now evidenced.
- Next diagnostic (still pre-I.10, separately authorized if needed): capture IE add-on manager / COM/IE policy / Code Integrity / AppLocker / ETW providers for COM activation or BHO enumeration signals; compare with a known-good non-MS BHO load on same runner (read-only/authorized). Do not weaken security.

## 14. Deliverables
- Report: `Development/Phase753I9/reports/ETW_DIAGNOSTIC_RERUN_REPORT.md`
- Evidence index: `Development/Phase753I9/reports/ETW_EVIDENCE_INDEX.md`
- Artifacts: `Development/Phase753I9/Rerun/*`
- Workflow run: https://github.com/Playerz-4/ie-reborn/actions/runs/51923834046
