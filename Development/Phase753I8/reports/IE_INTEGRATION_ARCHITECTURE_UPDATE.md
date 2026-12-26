# Phase 7.5.3I.8 IE Integration Architecture Update

## Status
**I.7 decision CONFIRMED (strengthened). No admin-free genuine-IE BHO discovery/loading path demonstrated.**

## New evidence (I.8, authorized disposable run 51919023653)
- Instrumented DLLs (DllMain + DllGetClassObject logging) built and registered temporarily in HKLM 64-bit + WOW6432Node (target CLSID only), then rolled back with snapshot verification.
- Genuine IE11 (COM-launched, x64 frame PID 4952 + x86 tab PID 4856) navigated about:blank, local loopback, and https://example.com.
- Result: **no Phase75AtlIeIntegration module observed** in either process at any snapshot; **BHO ATL log missing** (no DllMain, no DllGetClassObject, no SetSite/Advise/BeforeNavigate2). ETW image-load trace unavailable (logman session error), so loader-level proof is incomplete.
- Rollback verified (8 values/6 keys removed, 0 errors).

## What this means
- Strengthens Outcome A from I.7: genuine IE is not observed loading the BHO even with correct HKLM dual-arch registration and instrumented load logging.
- Does **not** prove the root cause is registry metadata vs policy vs IE hardening vs silent loader rejection; ETW loader trace is still needed for definitive "no attempt" vs "attempt rejected before DllMain".
- Does **not** create any admin-free BHO discovery mechanism. HKLM registration remains admin-requiring; HKCU was previously unproven (I.3).

## Architecture decision (unchanged)
1. **Genuine IE BHO integration (admin-free product goal): NOT VIABLE on available evidence.** No supported per-user discovery path demonstrated; HKLM path is admin-requiring and still not loading in tested WS2022 IE11 environment.
2. **Standalone per-user IE Reborn host (CEF/Chromium/Blink in own process): remains the realistic admin-free product architecture.** Must not be described as CEF rendering inside genuine IE.
3. **Further BHO-path work only if justified:** fix ETW capture (authorized disposable run), obtain loader-level evidence, and/or test on a non-WS2022 target Windows/IE environment. No policy/security/Protected Mode/EPM/Defender/ASR/UAC weakening. No HKCU/HKLM writes outside separately authorized disposable experiments.

## Constraints reaffirmed
- Admin-free product requirement unchanged.
- No registry writes outside explicitly authorized disposable-runner experiments; no persistent machine changes.
- No security-control weakening; no `--no-sandbox`; no Jade/Vega code; preserve Original/C2/C3.
- CEF-inside-genuine-IE and IE-originated authenticated IPC remain **NOT PROVEN**.
