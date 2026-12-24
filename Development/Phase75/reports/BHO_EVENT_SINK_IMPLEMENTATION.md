# BHO Event Sink Implementation (Phase 7.5.2)

**Date:** 2026-12-24
**Branch:** `phase75-ie-integration` (baseline `ee283c5`, final `c420bf8`)

## Summary

Implemented a real `DWebBrowserEvents2` COM event sink and connected it to the BHO lifecycle and connection-point subscription. No registry writes, no IE launch, no activation claims.

## Components

- `src/bho/RebornEventSink.h/.cpp` — dedicated `IDispatch` COM object registered with `IConnectionPoint::Advise`. Implements `IUnknown` (Interlocked refcount), `IDispatch` (`GetTypeInfoCount`, `GetTypeInfo`, `GetIDsOfNames`, `Invoke`), answers `IID_IUnknown`, `IID_IDispatch`, `DIID_DWebBrowserEvents2`. Holds a **non-owning** raw pointer to `RebornBHO` cleared via `DetachOwner()` before BHO destruction; prevents COM reference-count cycles between connection point, sink, and BHO.
- `src/bho/RebornBHO.h/.cpp` — `RebornBHO` implements `IObjectWithSite`, `IOleCommandTarget`, `IDispatch`; `QueryInterface` exposes `IID_IDispatch`/`DIID_DWebBrowserEvents2`; handles `BeforeNavigate2` (`DISPID 250`) argument extraction/validation and safe `Cancel` handling; `SetSite`/`Detach` own the connection lifecycle.
- `src/bho/BhoCom.h` — defines `kDispIdBeforeNavigate2 = 250` and retained CLSID constant (unregistered).
- `tests/bho_event_sink_tests.cpp` — 16 labeled mocked-COM tests.

## Verification level

Compile, interface, refcount, advise/unadvise, and event dispatch are **mocked-COM tested** in x86/x64 CI (`51531577291`, SUCCESS). **Genuine IE activation and live navigation interception remain unverified** (no authorized registration; ASR policy blocker unchanged).