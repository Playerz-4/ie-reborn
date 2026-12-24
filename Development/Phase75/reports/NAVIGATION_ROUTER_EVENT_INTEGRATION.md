# Navigation Router Event Integration (Phase 7.5.2)

**Date:** 2026-12-24

## Design

The BHO event sink is strictly an event source. `NavigationRouter` (`src/router/NavigationRouter.*`) remains the sole routing decision point; no second router was created.

New event-facing API: `NavigationRouter::HandleBeforeNavigate2(const NavigationEvent&)` returning `RouterDecision` (`kAllowBrowser`, `kCancelAndRouteToCef`, `kReject`) with ticket ID and message. Existing `CreateAndRoute`/`Cancel`/`Get`/`TicketCount` preserved for 7.5.1 compatibility; added `Complete`, `Fail`, `SetDuplicateWindowMs`, `SetTicketTtlMs`.

`NavigationEvent` carries `browser_instance`, `url`, `is_top_level`, `target_frame`, `tick_ms`. The router validates URL and browser instance, expires stale tickets, detects duplicate events, consults the single `NavigateFn` callback, and creates/updates navigation tickets. `kCancelAndRouteToCef` is returned only if the callback returns `true`; callback failure produces `kAllowBrowser` and a `kFailed` ticket so IE navigation is never needlessly blocked.

BHO `SetNavigationRouterForTest` / constructor injection supplies the shared `std::shared_ptr<NavigationRouter>`; no registry, IPC, or CEF runtime is involved in these tests.

## Preserved existing behavior

7.5.1 `bho_skeleton_tests.cpp` and `navigation_router_tests.cpp` remain intact and pass. Router tests extended to 13 cases covering valid/invalid URL, duplicate, expiration, multiple browser instances, redirect, cancellation, missing ticket, completion/failure.

## Verification

CI `51531577291` x86+x64 PASS. Mocked/in-process tests only; no live IE or CEF routing verified.