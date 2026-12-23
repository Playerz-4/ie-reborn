# CEF Browser Instance Design (Phase 7.3D.3)

**Date:** 2026-12-23  
**Status:** DESIGN ONLY

## 1. One browser instance per IE tab

- Mapping: `tab_id -> RendererRecord + CefBrowser + child HWND + pipe endpoint`.
- `VegaHost::start_renderer(tab_id, initial_url)` creates/starts the host process context and requests browser creation for that tab.
- `VegaHost::shutdown_renderer(tab_id)` closes only that tab's browser/context.

## 2. Unique tab identifiers

- `tab_id` is an opaque, non-empty string generated/owned by ReB0rn Host (not by renderer).
- Must be stable for tab lifetime and unique within session.
- Used in: `RendererIdentity`, `HostNavigationRequest`, `BridgeProtocol::Message.tab_id`, pipe name, profile dir.
- `renderer_id` identifies renderer process/instance; host validates tab/renderer pairing.

## 3. URL / navigation synchronization

| Direction | Mechanism | Validation |
|---|---|---|
| IE/BHO -> Host | BHO observes navigation intent; Router decides; TicketStore issues single-use ticket | Ticket must exist, match tab/URL, be unexpired, single-use |
| Host -> CEF | `BridgeProtocol` `Navigate` with `tab_id, renderer_id, request_id, ticket_id, url` | `validate()` requires url+ticket; host checks ticket before send |
| CEF -> Host | `UrlChanged`, `TitleChanged`, `LoadStarted/Finished/Failed` | `is_renderer_to_host_allowed()`; tab/renderer/request IDs validated |
| Host -> IE UI | ActiveX/DocObject/BHO updates address bar/title/status | Only after validated renderer event |

## 4. Browser creation / destruction

Creation:
1. Ensure tab state is `Stopped/NotConfigured` and config is launchable.
2. Build `RendererIdentity` (tab_id, renderer_id, pipe, profile).
3. Launch verified CEF host process (Phase 7.3E real impl) or attach to running process model as selected.
4. Create CEF browser with parent HWND from `HostWindowContract` once available.
5. On browser created -> `Running`.

Destruction:
1. `Shutdown`/`CloseBrowser`.
2. `OnBeforeClose` removes browser reference.
3. Detach HWND and mark `Stopped`.

## 5. Back / Forward / Reload / Stop

- Host sends allowed commands: `Back`, `Forward`, `Refresh` (Reload), `Stop`, `Shutdown`.
- CEF client handler executes browser navigation APIs.
- Renderer must not command host navigation; it reports results (`UrlChanged`, `Load*`).
- UI state (can go back/forward) can be added later as renderer-to-host status messages (additive protocol extension).

## 6. Multiple-tab isolation

- Separate browser instance and tab_id.
- Separate profile/cache directory by tab (or explicitly defined shared profile mode; default: isolated).
- Separate pipe endpoint or multiplexed session pipe with strict tab routing.
- Tickets are tab-bound and single-use.
- One tab crash must not close other tabs; host marks only affected tab `Crashed`.

## 7. C2 reference

C2 already manages multiple overlay tabs (`companion_tab_manager`) and per-tab browser controllers. Phase 7.3E can reuse the per-tab controller concept but adapt it to DocObject hosting and ticket-gated IPC.
