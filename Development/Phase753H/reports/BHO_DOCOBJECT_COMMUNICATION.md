# BHO / DocObject Communication (Phase 7.5.3H)

## Required relationship (design)
- BHO and DocObject are separate COM classes. BHO does not own rendering; DocObject does not own IE-wide navigation interception.
- Flow:
  1. BHO receives DWebBrowserEvents2 BeforeNavigate2 (top-level).
  2. BHO asks existing `NavigationRouter` for decision (no second router).
  3. On cancel-and-route decision, BHO creates/records `NavigationTicket` and sends authenticated IPC to CEF host (existing BhoIpcBridge).
  4. IE/DocObject activation path binds ReB0rn DocObject for the routed navigation target (registration/URL binding strategy to be selected during implementation; must be real, not fake).
  5. DocObject resolves associated ticket/browser context and hosts CEF-backed content.

## Tab association
- Use IWebBrowser2 identity/HWND + browser instance id + navigation ticket id.
- Do not rely on process-global singleton state alone (LCIE/Protected Mode/tab processes).
- Association data must be scoped to user session and authenticated IPC session.

## Safety/lifecycle rules
- No duplicate navigation interception loops (mark/recognize ReB0rn-owned navigations).
- No dual ownership of browser window.
- BHO detach must not destroy DocObject-owned resources except shared ticket cancellation.
- All COM refs released on detach/close; no cycles.

## Current status
- Existing code has BHO + router + IPC but no DocObject and no proven BHO-DocObject binding. Runtime association NOT PROVEN.
