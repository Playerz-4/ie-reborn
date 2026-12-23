# Navigation Router Report (Phase 7.3A Audit + Prototype)

**Status:** C2 routing exists (built previously). Phase 7.3A Jade-style router/ticket/bridge logic prototype implemented as source + unit-tested. No real IE/Vega integration.

## C2 (existing, preserved)
- `NormalizeUrlOrSearch()` (URL vs Bing search).
- `BeforeNavigate2` cancel+route to active CEF browser.
- `PollLocationChanges()` fallback (Stop Trident + route).
- Per-tab CEF browser manager.
- WinEventHook command routing (best-effort).

## Phase 7.3A prototype (new, source-only)
Location: `Development/Phase73/src/navigation/router.py`, `src/tickets/tickets.py`, `src/bridge/messages.py`

Implemented:
- URL detection/normalization (domain -> https, plain text -> Bing search).
- Search query to Bing conversion (`Minecraft`, `Windows 7` cases).
- Per-tab duplicate routing guard.
- ignore rules for `about:blank`, `javascript:`, `res://`.
- Navigation tickets: unique id, tab+renderer+URL binding, TTL expiry, single-use consume, replay rejection, mismatch rejection.
- Bridge message validation for required message types.

Automated tests (`py -3 -m unittest -v tests.test_router tests.test_tickets tests.test_bridge_messages`): **19 passed**.

## Not implemented / unverified
- Real BHO BeforeNavigate2 -> router wiring.
- ActiveX/Vega host consumption of routed tickets.
- Durable cross-process ticket store (current is in-memory Python reference).
- Redirect/popup/new-window policy in real IE.
- Real IE GUI/Favorites/address-bar/tab-title synchronization.

## Constraint notes
- Per-user only, no HKLM/admin, no sandbox disable, no Protected Mode bypass.
- C2/C3/Original unchanged.