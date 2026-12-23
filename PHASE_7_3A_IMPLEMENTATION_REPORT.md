# Phase 7.3A Implementation Report (Jade-Style, Source-Only)

**Date:** 2026-12-23  
**Scope:** `IE-Reborn/Development/Phase73/` only.  
**No registration/install performed. No HKLM. No admin. No Original/C2/C3 modified.**

## What was created

Source prototype under `Development/Phase73/`:

- `src/bho/RebornBHO.h/.cpp` — BHO COM skeleton (`IObjectWithSite`, `IDispatch`, DWebBrowserEvents2 advise/BeforeNavigate2 handler, connect/disconnect/refcounting).
- `src/navigation/router.py` — URL/search routing logic (Bing normalization, domain normalization, duplicate-per-tab guard, ignore rules).
- `src/navigation/RouterBridge.h` — C++ bridge placeholder.
- `src/tickets/tickets.py` — single-use/expiring/tab+renderer+URL-bound navigation tickets.
- `src/activex/RebornDocObject.h/.cpp` — ActiveX DocObject skeleton (`IOleObject`, `IOleInPlaceObject`, `IOleInPlaceActiveObject`, `IOleCommandTarget`, `IObjectWithSite`, basic activation/resize/lifecycle).
- `src/vega_host/VegaHost.h/.cpp` — Vega renderer host lifecycle skeleton (start/navigate/back/forward/refresh/stop/shutdown; no binary launch).
- `src/bridge/Bridge.h/.cpp` — C++ bridge message model/validation skeleton.
- `src/bridge/messages.py` — IPC message validation logic.
- `src/security/policy.py` — per-user/no-admin/no-HKLM/no-no-sandbox constants.
- `tests/test_router.py`, `tests/test_tickets.py`, `tests/test_bridge_messages.py` — automated unit tests.

## Component status

| Component | Status | Notes |
|---|---|---|
| ReB0rn BHO (source skeleton) | PARTIALLY IMPLEMENTED | COM interfaces/connect/disconnect/BeforeNavigate2 dispatch present. No registration, no real IE load test, routing-to-Vega wiring TODO. |
| Navigation Router | IMPLEMENTED (logic) / TESTED (unit) | URL/search/Bing/duplicate/tab cases covered by unit tests. Not integrated with real IE. |
| Navigation Tickets | IMPLEMENTED (logic) / TESTED (unit) | Single-use, expiry, tab/renderer/url mismatch, replay, unknown-ticket tests pass. |
| ActiveX DocObject (source skeleton) | PARTIALLY IMPLEMENTED | Key interfaces/lifecycle stubs present. Not registered/activated; many DocObject details TODO. |
| ReB0rn Vega Host | PARTIALLY IMPLEMENTED (skeleton) | Lifecycle/command API defined; no real Vega process launch/IPC. No binaries downloaded. |
| ReB0rn Bridge | PARTIALLY IMPLEMENTED | Message schema/validation implemented; real named-pipe transport/auth TODO. |
| Per-user registration test plan | IMPLEMENTED (document) | `PER_USER_REGISTRATION_TEST_PLAN.md`. |

## Automated tests

Command: `py -3 -m unittest -v tests.test_router tests.test_tickets tests.test_bridge_messages` (in `Development/Phase73`)

Result: **19 tests, OK** (0.013s).  
Covers: URL detection/normalization, Bing search conversion, duplicates, per-tab isolation, ticket single-use/expiry/mismatch/replay/unknown, IPC message validation.

## Build results

- **C++ build:** NOT BUILT / BLOCKED in this environment (no MSVC `cl.exe`/`msbuild`; CMake present but no compiler). Source skeletons are uncompiled.
- **Python logic tests:** PASS.

## Registration / installation

- **No COM/BHO/DocObject registration performed.**
- **No HKCU keys written.** No HKLM. No admin.
- Per-user test plan created: `PER_USER_REGISTRATION_TEST_PLAN.md`.

## Compatibility / blockers

- HKCU BHO load by genuine IE: UNVERIFIED (major blocker risk).
- HKCU ActiveX DocObject/MIME activation in genuine IE: UNVERIFIED.
- Genuine IE unavailable on standard Windows 11: major environment blocker.
- Vega binaries/build/provenance/licensing not approved; no download. GPL-3.0 Jade code not copied.
- Real integration requires supported genuine-IE Windows environment + explicit per-test registration authorization.

## Next recommended milestone (Phase 7.3B)

1. Compile Phase73 C++ skeletons in approved Windows CI (no registration).
2. Add unit tests for C++ router/ticket/bridge logic (native) or keep Python as reference spec.
3. On supported genuine-IE machine, run HKCU-only registration test plan (authorized, reversible).
4. Implement real BHO↔Router↔Ticket↔DocObject↔VegaHost wiring only after HKCU feasibility proven.
5. Integrate approved Vega binary/protocol with sandbox ON and per-user AppData profile.