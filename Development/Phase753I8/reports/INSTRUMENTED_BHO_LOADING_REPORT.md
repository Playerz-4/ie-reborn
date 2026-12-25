# Phase 7.5.3I.8 Instrumented BHO Loading Report (Preparation Stage)

## Status
**PREPARATION COMPLETE. Actual instrumented registration/IE experiment NOT EXECUTED (no authorization provided).**

Authorization required for execution: `YES_AUTHORIZE_PHASE753I8_DISPOSABLE_BHO_DIAGNOSTICS` (separate from I.6). No registry writes performed.

## Scope
- Audited I.7 instrumentation and hardened DllMain/DllGetClassObject diagnostics.
- Prepared instrumented workflow for disposable `windows-2022` runner.
- Verified rollback helper in-memory tests.
- Did not perform any registry writes or IE activation experiment.

## Instrumentation changes (non-invasive)
`Development/Phase75/src/atl/AtlModule.cpp`:
- Replaced `std::ofstream/std::string` logging with Win32 fixed-buffer logging (`CreateFileA/WriteFile`, `wnsprintfA`, `GetTempPathA`) to reduce loader-lock risk in DllMain.
- DllMain logs `PROCESS_ATTACH` / `PROCESS_DETACH` with timestamp, pid, tid, arch.
- DllGetClassObject logs requested CLSID, requested IID, HRESULT, timestamp, pid, tid, arch.
- No BHO activation behavior changed. No registry/policy changes.

## Build / tests (prep)
- Rollback/helper in-memory tests (`Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`): **8/8 PASS**.
- CI build (x64+x86 ATL, no registry writes): pending/recorded in GitHub Actions (see GitHub evidence in commit/PR context).

## Prepared workflow
`.github/workflows/test-phase753i8-bho-loader-diagnostics.yml`
- Default read-only. Exact auth gate: `YES_AUTHORIZE_PHASE753I8_DISPOSABLE_BHO_DIAGNOSTICS`.
- Builds x64+x86 instrumented DLLs, verifies hashes/arch, runs rollback tests.
- Authorized path (not run): snapshot HKLM dual-arch target CLSID only -> apply I.6-scope temp registration -> process inventory snapshots (pid/ppid/cmdline/session/path/modules) before/after launch/navigation -> best-effort ETW kernel image-load trace (`logman` Microsoft-Windows-Kernel-Image) -> controlled navigation (about:blank, loopback URL, example.com) -> collect BHO ATL log -> stop ETW -> rollback always + post-rollback snapshot verification.
- Uses I.6 helper scope guard (target CLSID only; no Policies/Flags/PreApproved/DocObject/HKCU).

## What I.8 will distinguish (when authorized)
- No image-load event / no module / no log => IE never loaded DLL (discovery/rejection/instrumentation gap remains possible).
- DllMain PROCESS_ATTACH but no DllGetClassObject => loaded but class factory not requested.
- DllGetClassObject with HRESULT/CLSID/IID => activation attempted; failure/success classified.
- SetSite/Advise/BeforeNavigate2 logs => lifecycle stage reached.

## Limitations
- Actual experiment not run; no loader trace / no IE process evidence collected.
- ETW parsing/availability on runner is best-effort and must be confirmed by artifacts.
- DllMain still performs minimal file I/O (safer than prior iostream, but not zero-risk under loader lock).
- No integrity-level capture yet; command line/ppid/session included.

## Rollback safety
- Reuses I.6 snapshot/apply/rollback/compare helper with scope guard and 8/8 in-memory tests passing.
