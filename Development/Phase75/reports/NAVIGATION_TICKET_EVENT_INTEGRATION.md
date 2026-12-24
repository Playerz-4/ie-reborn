# Navigation Ticket Event Integration (Phase 7.5.2)

**Date:** 2026-12-24

## Ticket fields (extended minimally)

`NavigationTicket` retains `id`, `browser_instance`, `url`, `state`, `reason` and adds `is_top_level`, `target_frame`, `created_tick_ms`, `last_seen_tick_ms`. `TicketState` adds `kExpired` (existing `kCreated`, `kRouted`, `kCancelled`, `kCompleted`, `kFailed` unchanged).

## Behavior

- Creation: one ticket per new `BeforeNavigate2` event, associated with the originating browser instance ID and URL; stored under `NavigationRouter::mu_`.
- Lookup: `Get(ticket_id)` returns `std::optional<NavigationTicket>` copy.
- Expiration: `kCreated`/`kRouted` tickets older than `ticket_ttl_ms_` (default 30000ms) transition to `kExpired` on router calls when a clock/tick is available; expired tickets are not reused for duplicate suppression.
- Duplicate detection: active ticket for same browser instance + URL within `duplicate_window_ms_` (default 2000ms) updates `last_seen_tick_ms` and returns `kAllowBrowser` without a new ticket or router callback.
- Completion/failure/cancel: `Complete`, `Fail`, `Cancel` enforce final-state rules; missing ticket returns `{false, "ticket not found", 0}`.
- Cleanup: tickets live for the lifetime of the `NavigationRouter` instance; BHO destruction releases its `shared_ptr` without touching router state directly.

## Tests

`tests/navigation_router_tests.cpp`: valid navigation, invalid URL, duplicate event, expired ticket, multiple browser instances, redirect, cancellation, missing ticket, complete/fail, navigation failure. CI `51531577291` x86+x64 PASS.