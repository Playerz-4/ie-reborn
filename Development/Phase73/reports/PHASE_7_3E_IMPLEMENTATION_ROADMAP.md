# Phase 7.3E Implementation Roadmap (Phase 7.3D.3)

**Date:** 2026-12-23  
**Status:** DESIGN ONLY — Phase 7.3E NOT STARTED

## Ordered milestones

| # | Milestone | Depends on | Key work | Acceptance criteria |
|---:|---|---|---|---|
| 1 | CEF dependency integration | D.2 decision | Pin CEF 156 binary distribution URL+SHA256; CMake `CEF_ROOT`; runtime layout; no download in source | CI downloads/verifies pinned CEF; no registry/sandbox changes |
| 2 | CEF initialization and shutdown | 1 | `CefExecuteProcess`/`CefInitialize`/`CefShutdown`; `CefSettings` (sandbox on, per-user paths) | Browser process starts/stops cleanly in isolated harness; no `--no-sandbox` |
| 3 | CEF subprocess management | 2 | bootstrap/same-exe model, process handles, exit polling, startup/shutdown timeouts | Subprocesses launch sandboxed; crash detected; forced kill only after timeout |
| 4 | ReB0rn CEF Host | 2,3 | Wire `VegaHost`/`VegaProcess` to real verified CEF launcher; config validation | `Phase73HostTests` still pass; new host integration tests pass |
| 5 | Actual Chromium browser creation | 4 | `CefBrowserHost::CreateBrowser` per tab, client handlers, URL/title/load events | Headless/hosted harness shows page load and events for one tab |
| 6 | HWND embedding | 5 | `HostWindowContract` real child HWND, resize/focus/detach, DocObject in-place activation path | Child renders inside parent HWND; resize/focus/close clean |
| 7 | Navigation integration | 5,6 | Ticket-gated Navigate, URL normalization/search-to-Bing, redirect/load events | Only ticketed navigations execute; URL/title sync works |
| 8 | Back/Forward/Reload/Stop | 7 | Bridge commands wired to CEF browser APIs | Commands work per tab; no cross-tab effect |
| 9 | Secure IPC | 4,7 | Named pipe server/client, SDDL ACL, client PID/SID verification, nonce, framing, limits | Authenticated IPC tests pass; invalid client rejected; no unauthenticated claim before tests |
| 10 | Per-user data directories | 1,2 | `%LOCALAPPDATA%\IE-Reborn` layout, profile/cache/log/config creation | Files only under allowed user paths; cleanup removes owned files |
| 11 | Crash recovery | 3,5,9 | Bounded restart, tab isolation, error surface | Crashed tab recovers or reports cleanly; no infinite loop |
| 12 | Runtime testing | all | Unit + CI + manual harness; later gated BHO/DocObject IE tests only with authorization | Evidence reports per milestone; no claims beyond tests |

## Dependencies / critical path

- 1 -> 2 -> 3 -> 4 -> 5 -> 6/7 -> 8.
- 9 (secure IPC) can start after 4 but must be complete before any "authenticated IPC" claim.
- 12 runs continuously; genuine IE embedding tests remain blocked by C.3 authorization/ASR.

## Risks / blockers

| Item | Type | Notes |
|---|---|---|
| Phase 7.3C BHO/DocObject runtime activation blocked (ASR/authorization) | External blocker | Prevents genuine IE embedding proof; does not block renderer harness milestones |
| Authenticated IPC not implemented | Implementation blocker | Must be done in milestone 9 before claim |
| CEF 156 support aging | Maintenance risk | Plan upgrade path after stable baseline |
| Codec/Widevine redistribution | Legal/licensing blocker for distribution | Review before shipping |
| Cross-IL/Protected Mode focus/embed quirks | Technical risk | Needs runtime validation on Win11 |

## Acceptance gate for starting 7.3E

- D.3 design accepted.
- Explicit authorization to begin implementation.
- Keep sandbox on, no registry writes in CI, no Jade GPL code, no Original/C2/C3 modification.
