# BHO Activation Report (Phase 7.3C)

**Status:** NOT ACTIVATION-TESTED (no HKCU registration performed). Source integration + compile verified.

## What was tested
- Read-only COM availability: ShellWindows could enumerate genuine IE windows/IWebBrowser2 objects on this machine (see `GENUINE_IE_AVAILABILITY_REPORT.md`).
- C++ compile (x86/x64) including new BHO->Router->Ticket wiring: PASS (GitHub Actions run 51293227524).

## What was not tested
- HKCU BHO registration.
- IE loading ReB0rn BHO (`SetSite` called by real IE).
- Real `DWebBrowserEvents2`/`BeforeNavigate2` firing into ReB0rn BHO.
- Navigation cancellation/handoff in real IE.
- Protected Mode behavior.

## Code status (source)
`Development/Phase73/src/bho/RebornBHO.*` now includes:
- top-level frame guard (`pDisp == browser_` via IUnknown identity)
- URL extraction from BeforeNavigate2
- `NavigationRouter::route_for_tab()` classification
- `TicketStore::issue()` before cancel
- `cancel=VARIANT_TRUE` only after ticket is issued (handoff prepared)
- no-cancel on route ignore/duplicate/failure

## Blockers
- No built/registerable DLL COM server packaging for ReB0rn BHO in this phase.
- No explicit per-test HKCU registration authorization executed.
- Genuine IE new-launch redirects to Edge in one test (environment caveat).

## Result
**BLOCKED / UNVERIFIED at runtime.** Compile-level integration only.