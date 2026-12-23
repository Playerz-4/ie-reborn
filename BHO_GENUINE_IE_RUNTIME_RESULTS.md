# BHO Genuine IE Runtime Results (Phase 7.3C.2)

**Status:** BLOCKED / NOT EXECUTED

## Pre-checks performed (no registry writes)
- DLL/utility source inspected; HKCU-only registration confirmed in code.
- CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` not present in HKCU/HKLM CLSID or BHO keys (no collision).
- Genuine IE COM/IEFrame was observed available in Phase 7.3C (read-only ShellWindows evidence).

## Not executed (missing explicit per-test authorization)
- HKCU apply for BHO
- Genuine IE load of `RebornBHO.dll`
- `IObjectWithSite::SetSite` observation
- `DWebBrowserEvents2` connection
- `BeforeNavigate2` top-level/subframe behavior
- Disconnect/cleanup on IE shutdown

## Evidence
None (no runtime test run). No fabricated results.