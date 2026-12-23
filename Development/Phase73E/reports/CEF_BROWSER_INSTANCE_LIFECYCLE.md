# CEF Browser Instance Lifecycle (Phase 7.3E.3)

**Date:** 2026-12-23

## Lifecycle

```text
CREATE REQUEST -> CREATING -> CREATED -> CLOSING -> CLOSED
                                   \-> ERROR
```

## Guards / rules

- Creation rejected before CEF initialization (`CEF not initialized`).
- Creation rejected while CEF is shutting down.
- Invalid parent HWND / empty URL rejected.
- Duplicate instance registration prevented (unique instance IDs).
- Close rejected for unknown ID.
- Close rejected for invalid state (not CREATED); already-closed/closing handled safely.
- All browser instances closed before CEF shutdown (smoke test waits for `AllClosed()` then shuts down).

## Evidence

CI runtime smoke (x86/x64): 2 browsers created, independent close verified (browser 1 closed while browser 2 remained CREATED), then browser 2 closed, then CEF shutdown.
