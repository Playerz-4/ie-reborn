# BeforeNavigate2 Runtime Report (Phase 7.5.3D)

## Code path (audited)
- `RebornBHO::Invoke` handles DISPID 250 (`BeforeNavigate2`) and delegates to `HandleBeforeNavigate2`.
- URL/frame extraction and top-level IUnknown identity check implemented.
- Router decision `kCancelAndRouteToCef` is the only path that sets `Cancel=VARIANT_TRUE`.
- On authorized route, BHO sends existing ticket via `BhoIpcBridge::SendNavigationRequest` (async).

## Genuine IE runtime
- Real DWebBrowserEvents2/BeforeNavigate2 from genuine IE: **NOT TESTED/BLOCKED** (BHO not activated in IE).
- No mocked test is presented as genuine IE proof.
