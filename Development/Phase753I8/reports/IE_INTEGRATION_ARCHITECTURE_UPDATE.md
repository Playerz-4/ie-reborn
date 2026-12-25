# Phase 7.5.3I.8 IE Integration Architecture Update (Preparation)

## Status
**NO CHANGE to I.7 architecture decision (prep only, no new runtime evidence).**

## I.7 decision (unchanged)
- Genuine IE BHO path is not proven working (I.3/I.6 blocked despite COM activation S_OK).
- No supported/documented admin-free genuine-IE BHO discovery path evidenced (HKLM documented; HKCU unproven).
- If admin-free is mandatory, per-user standalone IE Reborn host remains the realistic product architecture.

## What I.8 adds (preparation only)
- Safer DllMain/DllGetClassObject instrumentation for loader/load-attempt evidence.
- Prepared disposable-runner workflow with process inventory + best-effort ETW image-load trace + rollback verification.
- Still no evidence of IE loading/rejecting the BHO.

## Decision gate after authorized I.8 run
- If no DLL load/log/ETW image-load event: supports "IE never attempted to load" (discovery/policy/environment) — strengthens case against genuine-IE BHO as admin-free product path.
- If DLL load observed but class factory/object/site fails: investigate specific failure; does not by itself make path admin-free.
- If full lifecycle works: only then test IE-originated authenticated IPC / CEF rendering; still does not satisfy admin-free HKLM constraint.

## Constraints (unchanged)
- No HKLM/HKCU/policy/PM-EPM/Defender/ASR/UAC/security weakening.
- No --no-sandbox. No Jade/Vega code. Preserve Original/C2/C3.
- Any registry experiment requires separate explicit authorization and disposable runner only.
