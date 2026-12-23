# CEF Navigation Integration Design (Phase 7.3D.3)

**Date:** 2026-12-23  
**Status:** DESIGN ONLY

## 1. Navigation flow

```text
IE address bar/link/BHO event
  -> NavigationRouter (allow/deny/normalize)
  -> TicketStore issues single-use ticket (tab_id, url, expiry)
  -> Host validates ticket
  -> BridgeProtocol Navigate{tab_id, renderer_id, request_id, ticket_id, url}
  -> CEF browser LoadURL
  -> CEF load callbacks -> UrlChanged/TitleChanged/LoadStarted/Finished/Failed
  -> Host validates message -> updates IE UI state
```

## 2. Address bar / search

- Input normalization is host-side (existing router concept).
- If input is URL: normalize scheme/host.
- If input is search query: convert to Bing search URL (project rule; no IE search provider dependency for renderer navigation).
- Resulting URL is ticketed before dispatch.

## 3. Link/navigation types

- Top-level link clicks/new URL loads from renderer reported as `UrlChanged` events; host decides whether to reflect in IE UI.
- Popup/new-window requests become `PopupRequest` (renderer->host) and are policy-controlled; default: deny or route through host policy (no silent uncontrolled windows).
- Redirects: CEF follows normal redirects; final/committed URL reported via `UrlChanged`. Host must not issue duplicate ticketed navigations for redirect chains.

## 4. Ticket validation

- Required on every `Navigate` command (`BridgeProtocol.validate` already enforces `ticket_id`).
- Host checks: ticket exists, belongs to tab, URL matches normalized target, not expired, not consumed.
- Renderer-originated URL changes are **not** navigation commands; they are reports. Renderer cannot mint tickets.

## 5. Duplicate navigation prevention

- Use `request_id` per navigation attempt.
- Ignore stale `Load*`/`UrlChanged` events whose request context is obsolete (additive state tracking in host).
- Suppress re-entrant BHO navigations when URL already active for tab.
- Deduplicate same-URL rapid repeats within short window (policy in router/host).

## 6. Back/Forward/Reload/Stop

- Commands from IE UI/BHO -> host -> `Back/Forward/Refresh/Stop` bridge messages.
- No ticket required for these commands (they do not introduce new untrusted target URL), but tab/renderer/request IDs required.
- CEF executes if browser can navigate back/forward.

## 7. Error handling

- Invalid/expired/replayed ticket: reject, log, no renderer navigation.
- Disallowed URL scheme: reject at router.
- Load failure: `LoadFailed` message with error code/text; host shows controlled error state.

## 8. Compatibility

- Reuses existing `NavigationRouter`, `TicketStore`, `BridgeProtocol`, `VegaHost::navigate` shape.
- No change to BHO/DocObject contracts in this phase.
