# CEF Lifecycle State Machine Report (Phase 7.3E.2)

**Date:** 2026-12-23

## States

- `UNINITIALIZED`
- `CONFIGURING`
- `INITIALIZING`
- `INITIALIZED`
- `SHUTTING_DOWN`
- `SHUTDOWN`
- `ERROR`

## Allowed transitions

| From | To | Meaning |
|---|---|---|
| UNINITIALIZED | CONFIGURING | begin configuration |
| CONFIGURING | INITIALIZING | begin CEF initialization |
| INITIALIZING | INITIALIZED | CefInitialize succeeded |
| INITIALIZING | ERROR | CefInitialize/config/runtime failure |
| INITIALIZED | SHUTTING_DOWN | begin shutdown |
| SHUTTING_DOWN | SHUTDOWN | CefShutdown completed |
| SHUTTING_DOWN | ERROR | shutdown/internal failure |
| any non-terminal | ERROR | explicit failure |

## Rejected transitions / guards

- Duplicate initialization: rejected when already configuring/initializing/initialized.
- Shutdown before initialization: rejected from UNINITIALIZED/CONFIGURING/INITIALIZING.
- Reinitialization after shutdown: rejected (`SHUTDOWN -> CONFIGURING/INITIALIZING` not supported by manager).
- Invalid ordering: e.g. UNINITIALIZED -> INITIALIZING, CONFIGURING -> INITIALIZED, INITIALIZED -> CONFIGURING.
- Terminal states: SHUTDOWN/ERROR do not accept normal forward transitions.

## Validation

- Unit tests cover initial state, happy path, duplicate init, shutdown-before-init, invalid transitions, reinit-after-shutdown, error state, config validation, default sandbox/per-user config.
- Real CEF init/shutdown path is exercised by `Phase73EHost --lifecycle-smoke` (see build/test report for actual CI result).
