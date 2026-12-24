# HKCU BHO Feasibility Report (Phase 7.5.3F)

## Status: CANDIDATE FEASIBLE FOR DISPOSABLE RUNNER TEST — NOT AUTHORIZED / NOT EXECUTED

## Evidence supporting feasibility
- Genuine IE11 x64 launches on windows-2022 runner (actual process observed).
- InternetExplorer.Application COM activates on runner.
- ReB0rn DLL artifacts exist (x64/x86, correct exports).
- Runner is disposable (no user school machine impact).

## Blocking gate
- Registration requires temporary registry writes (HKCU). Initial workflow was read-only by design.
- Explicit authorization required before any registry change, even on disposable runner.

## Proposed minimal authorized experiment (disposable runner only)
1. Download built x64 `Phase75BhoSkeleton.dll` artifact to runner temp.
2. Create HKCU CLSID + InprocServer32(ThreadingModel=Apartment) pointing to that DLL.
3. Create HKCU BHO entry for same CLSID.
4. Run `CoCreateInstance` for CLSID (expect success/failure with HRESULT).
5. Launch x64 IE `-Embedding` / navigate via COM object and check for BHO load evidence (module list/log).
6. Delete all created HKCU keys (rollback) and report.

## Risks / constraints
- HKCU BHO discovery may not be honored by IE on this image (unknown until tested).
- Defender/ASR may block DLL load; if blocked, stop and report.
- No HKLM, no policy bypass.
