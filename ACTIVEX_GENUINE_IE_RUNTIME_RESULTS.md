# ActiveX Genuine IE Runtime Results (Phase 7.3C.2)

**Status:** BLOCKED / NOT EXECUTED

## Pre-checks performed (no registry writes)
- DLL/utility source inspected; HKCU-only registration confirmed in code.
- CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000002}` not present in HKCU/HKLM CLSID keys (no collision).
- x86/x64 DLL exports verified in CI (Phase 7.3C.1).

## Not executed (missing explicit per-test authorization)
- HKCU apply for DocObject
- `DllGetClassObject`/class factory invocation by IE
- OLE initialization / in-place activation
- Parent window/sizing behavior
- Shutdown/object cleanup

## Evidence
None (no runtime test run). No fabricated results.