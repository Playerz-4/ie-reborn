# BeforeNavigate2 Implementation (Phase 7.5.2)

**Date:** 2026-12-24

## Handler (`RebornBHO::Invoke` -> `HandleBeforeNavigate2`)

- Only `DISPID 250` (`DISPID_BEFORENAVIGATE2`) is processed; other DISPIDs return `S_OK` (ignored).
- Validates `pDispParams`, `rgvarg`, `cArgs >= 7`, and `pDisp` (`VT_DISPATCH` or `VT_DISPATCH|VT_BYREF`).
- Extracts URL via `VariantToUrlString` supporting `VT_BSTR`, `VT_BSTR|VT_BYREF`, `VT_VARIANT|VT_BYREF` and UTF-16 -> UTF-8 conversion.
- Extracts `TargetFrameName` via `VariantToString`; checks top-level navigation by comparing `IUnknown` identity of `pDisp` with the stored browser object (frame navigations are ignored).
- Flags/PostData/Headers are accepted but not interpreted; `Cancel` pointer must be `VT_BOOL|VT_BYREF`, otherwise navigation is left untouched.
- Rejects invalid URL schemes and malformed data via Navigation Router; does not cancel on rejection.
- `Cancel` is set to `VARIANT_TRUE` **only** when `RouterDecision::kCancelAndRouteToCef` is returned (router explicitly authorized routing to CEF host). Otherwise `Cancel` is unchanged.

## Loop/redirect safety

Duplicate events (same browser instance + URL within duplicate window) return `kAllowBrowser` without cancelling or re-routing. Redirects to a different URL create a new ticket and can be routed independently. No recursive calls back into `Invoke`.

## Tests (mocked COM)

`TestBeforeNavigate2RoutesAndCancels`, `TestBeforeNavigate2InvalidUrlDoesNotCancel`, `TestDuplicateEventNoReroute`, `TestRouterFailureDoesNotCancel`, `TestMalformedInvokeParams`, `TestMultipleBrowserInstances`, `TestRedirectDifferentUrlSameBrowser`, `TestBrowserShutdownDuringNavigationCleanup` — CI `51531577291` x86/x64 PASS.

Mocked `BeforeNavigate2` invocation proves handler logic only; **not live IE navigation interception**.