# BHO Event Lifecycle Report (Phase 7.5.2)

**Date:** 2026-12-24

## Lifecycle sequence (implemented)

1. `RebornClassFactory::CreateInstance` -> `RebornBHO` (refcount 1, `g_server_objects` incremented).
2. `SetSite(site)` -> `Detach()` old state -> AddRef site -> query `IID_IWebBrowser2` (fallback `IID_IConnectionPointContainer`) -> derive `browser_instance_id_`.
3. `ConnectSink()` -> `IConnectionPointContainer::FindConnectionPoint(DIID_DWebBrowserEvents2)` -> `RebornEventSink` -> `IConnectionPoint::Advise` -> store cookie.
4. `Invoke(BeforeNavigate2)` -> sink forwards to BHO -> `NavigationRouter::HandleBeforeNavigate2` -> optional `*cancel = VARIANT_TRUE`.
5. `SetSite(nullptr)` or BHO destruction -> `Detach()` -> `Unadvise(cookie)` -> release CP -> `sink_->DetachOwner()` -> release sink -> release browser/site -> reset instance ID.
6. Destructor decrements `g_server_objects`.

## Safety properties

- Repeated `SetSite()` detaches prior state first (no duplicate subscriptions or leaked refs).
- `SetSite(nullptr)` fully detaches; late sink callbacks are no-ops.
- `RebornEventSink` holds a non-owning BHO pointer so `Advise` AddRef on the sink cannot form a refcount cycle with BHO's CP reference (verified by `TestReferenceReleaseOnDestroy`).
- Failed `FindConnectionPoint` or `Advise` releases partial refs; `SetSite` still returns `S_OK`.

## Verification

`TestSetSiteRepeatedAndNull`, `TestBrowserShutdownDuringNavigationCleanup`, `TestReferenceReleaseOnDestroy`, `TestConnectionPointAdviseUnadvise` — CI `51531577291` x86/x64 PASS with mocked COM. Genuine IE lifetime untested.