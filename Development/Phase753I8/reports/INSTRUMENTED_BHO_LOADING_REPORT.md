# Phase 7.5.3I.8 Instrumented BHO Loading Report

## Status
**PARTIAL / BLOCKED (authorized disposable-runner experiment executed; no BHO load/DllMain/DllGetClassObject observed; ETW image-load trace unavailable).**

## Authorization / scope
- Explicit user authorization: `YES_AUTHORIZE_PHASE753I8_DISPOSABLE_BHO_DIAGNOSTICS` (separate from I.6).
- Disposable GitHub-hosted `windows-2022` runner only (run 51919023653). No local/school machine changes.
- Temporary HKLM 64-bit + WOW6432Node registration applied for target BHO CLSID only: `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (I.6 scope: CLSID + InprocServer32 + ThreadingModel + BHO discovery/NoExplorer). No HKCU, no DocObject, no PreApproved/Flags/Policies/Ext, no PM/EPM, no Defender/ASR/UAC/policy/security changes.

## Run / commits
- Workflow: `.github/workflows/test-phase753i8-bho-loader-diagnostics.yml` (reconstructed; was 3-byte BOM/missing on main). Main dispatch copy: `8c41c3a`. Feature-branch workflow commit: `7182ecb` (`phase75-ie-integration`).
- Instrumented source: `Development/Phase75/src/atl/AtlModule.cpp` (`24569be`) — Win32 fixed-buffer logging for DllMain PROCESS_ATTACH/DETACH and DllGetClassObject (CLSID/IID/HRESULT/timestamp/pid/tid/arch); no activation/registration behavior change.
- Build CI (instrumented): https://github.com/Playerz-4/ie-reborn/actions/runs/51853645199 (SUCCESS).
- Experiment run: https://github.com/Playerz-4/ie-reborn/actions/runs/51919023653 (FAILURE at diagnostic step; rollback step succeeded; artifacts uploaded).

## DLLs (built by run 51919023653)
| Arch | SHA256 | Machine | Exports |
|---|---|---:|---|
| x64 | `1F3AE0FD9C2892F7C022944C5EC57749D65438976F61F04AFE6DE5D07A00A2E6` | 0x8664 | DllGetClassObject/CanUnloadNow/RegisterServer/UnregisterServer OK |
| x86 | `AC0239DD5E1AFF628571EF0F88942149492C961DA635AF92B3543EDEFF6DA413` | 0x014C | OK |

## Rollback / in-memory tests
- `HklmBhoExperiment.Tests.ps1`: 8/8 PASS (pre-run local validation).
- Pre-write snapshot: `registry_snapshot_before.json` (3592 bytes).
- Apply: 6 keys created, 8 values created, 0 pre-existing values changed (`registry_apply.json`).
- Rollback (`always()`): **OK=true**, removed 8 values / 6 keys, 0 errors (`registry_rollback.json`). Post-rollback snapshot verification step succeeded.

## IE process inventory (genuine IE COM launch)
| Snapshot | iexplore processes |
|---|---:|
| before-launch | 0 |
| after-launch | PID 4952 (x64, `C:\Program Files\Internet Explorer\iexplore.exe`, ppid 996, session 2, `-Embedding`) + PID 4856 (x86, `C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE`, ppid 4952, session 2, `SCODEF:4952 CREDAT:17410 /prefetch:2`) |
| after-about-blank | same 2 PIDs |
| after-loopback | same 2 PIDs |
| after-navigation (example.com) | same 2 PIDs |
| after-quit | PID 4952 remained (x64 frame) |

Architecture/path/cmdline/ppid/session/start captured. Integrity level/SID not captured by this script.

## Module-load / loader evidence
- BHO module (`Phase75AtlIeIntegration`) loaded: **False** in all observed x64/x86 iexplore processes at all snapshots.
- x64 PID 4952 module count: 86 (launch) -> 101 (about:blank) -> 101 (loopback) -> 106 (example.com) -> 105 (after quit).
- x86 PID 4856 module count: 78 -> 93 -> 94 -> 115 (then exited before after-quit snapshot).
- No module-enum errors reported.
- BHO ATL log (`%TEMP%\ie_reborn_bho_atl.log`): **MISSING**. No DllMain PROCESS_ATTACH/DETACH, no DllGetClassObject, no SetSite/Advise/BeforeNavigate2.
- ETW image-load trace (`logman` Microsoft-Windows-Kernel-Image 0x10 0x4): **NOT CAPTURED**. Start error: "Element not found." Stop error: "Data Collector Set was not found." ETL missing. This is an instrumentation limitation (provider/session syntax/name issue on runner), not evidence of no load.

## Controlled navigation
- `InternetExplorer.Application` COM object: OK.
- `about:blank`: navigated.
- Local loopback (`http://127.0.0.1:49215/`, deterministic TcpListener response): request served YES, navigated.
- `https://example.com`: navigated.

## Observed failure stage (best classification)
**Outcome A (most consistent): no DLL image-load/log/module evidence observed in enumerated IE processes.**
- Distinguishes: no DllGetClassObject/SetSite callbacks observed (rules out "loaded and activated"). 
- Cannot prove: "IE never attempted to load" vs "IE attempted but loader rejected before our DllMain/ETW capture" vs "loaded in inaccessible context" because ETW was unavailable and DllMain log absence is only corroborative.
- No evidence of class-factory rejection (no DllGetClassObject log).

## Limitations
- ETW image-load trace did not run (logman session/provider issue). No loader-level image-load event record.
- DllMain logging exists but was not hit; cannot distinguish "not loaded" from "loaded then crashed before log" (though module snapshots did not observe DLL).
- Integrity level / user SID / AppContainer/EPM token context not captured.
- Diagnostic step ended as GitHub step failure (likely due to logman stderr/nonzero handling) after evidence collection; rollback still executed and verified.
- No HKCU/DocObject/policy/PM-EPM/Defender/ASR/UAC changes; no local machine changes.

## Conclusion
The authorized, rollback-verified I.8 experiment produced no evidence that genuine IE11 loaded the instrumented ReB0rn BHO DLL (x64 or x86), no DllMain/GetClassObject logs, and no module presence in the observed IE frame/tab processes during controlled navigations. Because ETW image-load tracing was unavailable, this is strong negative runtime evidence but not definitive loader proof. It reinforces I.7: the HKLM dual-arch registration + activatable COM BHO is still not being loaded by genuine IE in this WS2022 environment. No CEF-inside-IE / IE-originated IPC was demonstrated.
