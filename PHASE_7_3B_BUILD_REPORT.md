# Phase 7.3B Build / Validation Report

**Date:** 2026-12-23  
**Scope:** `IE-Reborn/Development/Phase73/` only (source-only COM foundation).  
**No registration/install performed. No HKLM. No admin. No Vega download. No Original/C2/C3 modified.**

## Summary
- Phase 7.3A C++ skeletons were compile-validated on Windows (MSVC) via GitHub Actions, x86 + x64.
- Initial build failed due to missing `docobj.h` for `IOleCommandTarget`/`OLECMD`; fixed and rebuilt successfully.
- Existing 19 Python unit tests re-run locally: **PASS**.
- No COM registration, no genuine IE load test, no Vega integration.

## GitHub Actions (compile-only)
- Workflow: `.github/workflows/build-phase73-foundation.yml` (new, compile-only; no registration/install)
- Branch: `phase73b-com-foundation`
- Fix commit: `f2aa8ac` ("Phase 7.3B: fix ActiveX compile (add docobj.h for IOleCommandTarget)")
- Passing run: https://github.com/Playerz-4/ie-reborn/actions/runs/51289514361
- Jobs: Phase73 (x86) ✓ 32s, Phase73 (x64) ✓ 38s

## Build results
| Arch | Status | Outputs |
|---|---|---|
| x86 | PASS (compile-only) | `reborn_phase73_bho.lib` (52534 B), `reborn_phase73_activex.lib` (55334 B), `reborn_phase73_host.lib` (30788 B) |
| x64 | PASS (compile-only) | `reborn_phase73_bho.lib` (65578 B), `reborn_phase73_activex.lib` (59764 B), `reborn_phase73_host.lib` (78792 B) |

## Python tests (re-run)
Command: `py -3 -m unittest tests.test_router tests.test_tickets tests.test_bridge_messages` (Development/Phase73)
Result: **Ran 19 tests in 0.011s — OK**

## Architecture integration review (BHO -> Router -> Tickets -> DocObject)
**Current state:** components exist as isolated source skeletons; no real end-to-end wiring.

Required integration contracts (to implement next):
- `IBrowserIdentity`: provides stable `tab_id` (IE TabWindowClass HWND / frame cookie) and IWebBrowser2 identity.
- `INavigationRouter` (C++): `RouteDecision Classify/Route(tab_id, raw_url, is_top_level, source)` returning action/url/reason.
- `ITicketStore`: `Issue(tab_id, renderer_id, url, ttl)` / `Consume(ticket_id, tab_id, renderer_id, url)` (single-use, expiry).
- `IRendererHost`: `EnsureRenderer(tab_id)`, `Navigate(ticket,url)`, `Back/Forward/Refresh/Stop`, events for URL/title/load/popup/download.
- `IBridge`: authenticated per-user IPC (named pipe with current-user ACL) carrying validated messages with tab+renderer+ticket binding.
- `BeforeNavigate2` flow (planned): top-level only -> router classifies -> issue ticket -> cancel Trident (`VARIANT_TRUE`) -> send NAVIGATE(ticket,url) to DocObject/VegaHost -> on failure, report blocked (no silent Trident fallback for supported URLs except explicit policy).

Missing now: real tab identity, C++ router/ticket implementation parity with Python, ticket persistence/cross-process store, DocObject navigation command wiring, bridge transport, renderer lifecycle.

## Status
- C++ compile (x86/x64): **BUILT (static libs)**
- Python tests: **TESTED/PASS**
- BHO COM interfaces: **REVIEWED/PARTIALLY IMPLEMENTED** (not IE-tested)
- ActiveX COM interfaces: **REVIEWED/PARTIALLY IMPLEMENTED** (not IE-tested)
- Runtime IE integration: **UNVERIFIED/BLOCKED**
- Per-user registration: **NOT PERFORMED** (plan only)