# BHO COM Interface Verification (Phase 7.5.1)

**Date:** 2026-12-23

## Compile-time / unit-tested (safe)

- `QueryInterface` supports `IUnknown`, `IObjectWithSite`, `IOleCommandTarget` (unit test PASS in CI when build passes).
- Refcount behavior: AddRef/Release tested.
- `SetSite`/`GetSite`: stores/releases site; QI for IWebBrowser2 attempted; Detach releases references.
- Class factory: QI for `IClassFactory`, `CreateInstance` returns requested interface, `LockServer` toggles lock count.

## Not runtime-verified

- Actual COM registration / COM runtime activation by IE.
- DWebBrowserEvents2 connection point.
- BeforeNavigate2/navigation event delivery.
- In-process behavior inside `iexplore.exe`.
