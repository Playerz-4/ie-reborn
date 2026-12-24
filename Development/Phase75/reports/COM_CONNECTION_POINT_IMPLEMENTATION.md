# COM Connection-Point Implementation (Phase 7.5.2)

**Date:** 2026-12-24

## Subscription flow (`RebornBHO::SetSite` -> `ConnectSink`)

1. `SetSite(pUnkSite)` calls `Detach()` first (safe for repeated calls and `SetSite(nullptr)`).
2. Stores `site_` with `AddRef`; queries `IID_IWebBrowser2` (fallback `IID_IConnectionPointContainer` for mocked tests) and keeps `browser_` as `IUnknown*` with its own ref.
3. Derives non-zero `browser_instance_id_` from the browser pointer (hash of 64-bit value; x86-safe).
4. `ConnectSink()` queries `IID_IConnectionPointContainer` from `browser_`, calls `FindConnectionPoint(DIID_DWebBrowserEvents2, &cp)`, creates `RebornEventSink`, calls `cp->Advise(sink, &cookie)`, and stores `connection_point_`, `sink_`, `advise_cookie_`, `advised_`.
5. Duplicate `Advise` is prevented by `if (advised_) return S_OK;`. Failure paths release all acquired references and leave `advised_ == false`; `SetSite` remains `S_OK` (non-fatal subscription failure).

## Cleanup (`DisconnectSink` / `Detach` / destructor)

1. If advised, `connection_point_->Unadvise(advise_cookie_)`.
2. Releases `connection_point_`.
3. Calls `sink_->DetachOwner()` then releases `sink_` — breaks the potential `CP -> sink -> BHO -> CP` reference-count cycle. Late `Invoke` calls see `owner_ == nullptr` and no-op.
4. Releases `browser_` and `site_`; resets `browser_instance_id_`.
5. Repeated `Unadvise`/`Detach` is idempotent.

## Tests (mocked COM)

`TestConnectionPointAdviseUnadvise`, `TestFailedSubscription`, `TestFailedAdvise`, `TestSetSiteRepeatedAndNull`, `TestBrowserShutdownDuringNavigationCleanup`, `TestReferenceReleaseOnDestroy` — CI `51531577291` x86/x64 PASS.

Mocked `MockBrowser`/`MockConnectionPoint` only; **no genuine IE connection-point activation**.