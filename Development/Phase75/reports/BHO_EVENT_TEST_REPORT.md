# BHO Event Test Report (Phase 7.5.2)

**Date:** 2026-12-24
**CI:** https://github.com/Playerz-4/ie-reborn/actions/runs/51531577291 (SUCCESS)
**Jobs:** x86 `159258962289` PASS, x64 `159258961899` PASS, `0 Error(s)` both architectures

## Test suites (all preserved and passing)

| Executable | Coverage | Result |
|---|---|---|
| `Phase75BhoTests.exe` | 7.5.1 BHO skeleton/QI/class factory/refcount | PASS (x86+x64) |
| `Phase75NavigationRouterTests.exe` | 13 router/ticket tests (valid, invalid URL, duplicate, expired, multi-instance, redirect, cancel, missing ticket, complete/fail) | PASS (x86+x64) |
| `Phase75BhoEventSinkTests.exe` | 16 mocked-COM event sink / connection-point / lifecycle tests | PASS (x86+x64) |

## Mocked COM test list (`Phase75BhoEventSinkTests`)

1. `TestSinkQueryInterfaceAndRefCount` — QI for `IDispatch`/`DIID_DWebBrowserEvents2`, refcount
2. `TestDispatchBasics` — `GetTypeInfoCount`, `GetTypeInfo`, `GetIDsOfNames`, unknown DISPID
3. `TestDedicatedEventSinkInterface` — sink QI/AddRef/Release/detached Invoke
4. `TestConnectionPointAdviseUnadvise` — Advise/cookie/duplicate rejection/Unadvise/repeated cleanup
5. `TestFailedSubscription` — `FindConnectionPoint` failure
6. `TestFailedAdvise` — `Advise` failure
7. `TestBeforeNavigate2RoutesAndCancels` — router-authorized cancel + ticket creation
8. `TestBeforeNavigate2InvalidUrlDoesNotCancel` — `javascript:` rejected without cancel
9. `TestDuplicateEventNoReroute` — duplicate event does not cancel/reroute
10. `TestRouterFailureDoesNotCancel` — router declines -> browser allowed
11. `TestMalformedInvokeParams` — null/too-few/wrong-VARIANT `DISPPARAMS`
12. `TestSetSiteRepeatedAndNull` — repeated `SetSite`, `SetSite(nullptr)`
13. `TestMultipleBrowserInstances` — independent browser IDs/tickets
14. `TestRedirectDifferentUrlSameBrowser` — redirect to new URL routed
15. `TestBrowserShutdownDuringNavigationCleanup` — detach + late Invoke no-op
16. `TestReferenceReleaseOnDestroy` — no COM reference leak/cycle

## Important limitation

**All COM objects in these tests are mocks.** CI success proves compilation and mocked event-handler behavior only. It does **not** prove genuine IE activation, BHO load by IE, live `BeforeNavigate2` delivery, or authenticated IPC.