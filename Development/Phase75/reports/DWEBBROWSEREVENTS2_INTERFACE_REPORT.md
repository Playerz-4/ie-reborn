# DWebBrowserEvents2 Interface Report (Phase 7.5.2)

**Date:** 2026-12-24

## Interface surface

`RebornEventSink` and `RebornBHO` both implement `IDispatch` and respond to `QueryInterface` for `IID_IUnknown`, `IID_IDispatch`, and `DIID_DWebBrowserEvents2`.

| Method | Implementation |
|---|---|
| `QueryInterface` | Validates `ppv`, nulls output, returns `E_NOINTERFACE` for unknown IIDs, `AddRef()` on success |
| `AddRef`/`Release` | `InterlockedIncrement`/`InterlockedDecrement`; `delete this` at zero |
| `GetTypeInfoCount` | `*pctinfo = 0`, `S_OK`; `E_POINTER` if null |
| `GetTypeInfo` | `*ppTInfo = nullptr` if provided; `E_NOTIMPL` |
| `GetIDsOfNames` | `DISP_E_UNKNOWNNAME` (event DISPIDs only, no named members) |
| `Invoke` | Validates DISPID (`kDispIdBeforeNavigate2 = 250` only); ignores other DISPIDs; checks `DISPPARAMS` and `rgvarg`, requires `cArgs >= 7`, rejects unsupported `VARIANT` types safely; `RebornEventSink::Invoke` no-ops if owner detached |

## BeforeNavigate2 parameter layout (reverse order in `DISPPARAMS`)

`[0] Cancel (VT_BOOL|VT_BYREF)`, `[1] Headers`, `[2] PostData`, `[3] TargetFrameName`, `[4] Flags`, `[5] URL (VT_BSTR / VT_BSTR|VT_BYREF / VT_VARIANT|VT_BYREF)`, `[6] pDisp (VT_DISPATCH / VT_DISPATCH|VT_BYREF)`.

Unsafe/unexpected `VARIANT` types are ignored without cancelling; no unsafe casts or raw pointer dereferences. `Cancel` is only set to `VARIANT_TRUE` when the Navigation Router explicitly authorizes routing to CEF.

## Evidence

`tests/bho_event_sink_tests.cpp` (CI `51531577291`, x86/x64 PASS): `TestSinkQueryInterfaceAndRefCount`, `TestDispatchBasics`, `TestDedicatedEventSinkInterface`, `TestMalformedInvokeParams`.

Mocked COM tests only; no genuine IE event delivery proven.