# Current BHO Audit (Phase 7.5.3D)

## Scope
Audited `Development/Phase75/src/bho/*` (current codebase only; no old implementation comparison).

## Findings
- **Exports/registration surface:** `DllMain`, `DllGetClassObject`, `DllCanUnloadNow` exported (`Phase75BhoSkeleton.def`). CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (`BhoCom.h`). No `DllRegisterServer`/`DllUnregisterServer` (no self-registration code).
- **Class factory:** `RebornClassFactory` supports `IClassFactory`, correct `CreateInstance`/`LockServer`, aggregation rejected, COM refcounting OK.
- **BHO object:** Implements `IObjectWithSite`, `IOleCommandTarget` (stub), `IDispatch` (event sink surface). QI supports IUnknown/IObjectWithSite/IOleCommandTarget/IDispatch/DIID_DWebBrowserEvents2.
- **SetSite/GetSite:** Stores site, prefers `IWebBrowser2` then CPC fallback, derives stable-ish browser instance id, attempts connection-point advise. Non-fatal on advise failure. Detaches on SetSite(null). GetSite QIs site.
- **Connection point:** Uses `IConnectionPointContainer::FindConnectionPoint(DIID_DWebBrowserEvents2)` + `Advise`. Stores cookie/point/sink; `Unadvise` on disconnect. Duplicate-advise guarded.
- **Event sink:** Separate `RebornEventSink` COM object (no BHO<->CP ref cycle). Raw non-owning owner pointer cleared by `DetachOwner()` before release. Late events ignored safely.
- **BeforeNavigate2:** Handles DISPID 250; extracts URL (BSTR/BSTR|BYREF/VARIANT|BYREF), frame name, top-level check via IUnknown identity. Only top-level routed. Cancel set to VARIANT_TRUE only when router returns `kCancelAndRouteToCef`. Malformed args ignored safely.
- **Navigation router integration:** Uses existing `NavigationRouter::HandleBeforeNavigate2` (authoritative; no second router). Creates default router if missing.
- **IPC integration (software):** Uses existing `BhoIpcBridge` (Phase 7.5.3A authenticated named-pipe client). Bridge is non-blocking; failures fail ticket. Bootstrap read/write helper added (`IpcBootstrap`) and `EnsureIpcBridgeLocked()` method exists for bootstrap-based connection, but automatic invocation from SetSite was not enabled (to preserve existing test lifecycle); host publishes bootstrap. No registry writes.
- **Cleanup/refcount:** Server object/lock counters maintained. Detach releases site/browser/CP/sink, stops bridge, notifies browser shutdown.
- **Defects fixed in this phase:** added bootstrap-based auto-connect path for real IE-host integration; added bootstrap publish/delete in Phase75C host; no unsafe fallback added.

## Remaining risks / not proven by static audit
- Genuine IE loading/SetSite call sequence not runtime-proven.
- Some IE environments pass BeforeNavigate2 args with different variant shapes; code handles common cases but not all possible COM variants.
- No DllRegisterServer (manual HKCU registration would be external/authorized action).
- No telemetry/log file (OutputDebugString not added to avoid noisy/unreviewed behavior in this pass).

