# Registration-Free COM Test Report (Phase 7.5.3B)

## Test
- Source: `Development/Phase75/tests/regfree_com_tests.cpp`
- CMake target: `Phase75RegFreeComTests`
- CI step: "Run registration-free COM feasibility test (no registry writes)" in `.github/workflows/build-phase75-ie-integration.yml`

## Method
1. Read-only check: CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` not registered in HKCR.
2. Write a temporary activation-context manifest next to test exe (test artifact only; no registry).
3. `CreateActCtxW` / `ActivateActCtx` with DLL directory.
4. `CoCreateInstance(CLSID_RebornPhase75BHO, CLSCTX_INPROC_SERVER)`.
5. QI for `IObjectWithSite` and `IOleCommandTarget`.
6. Read-only check: CLSID still not registered after test.
7. Confirm `CoCreateInstance` without activation context fails.

## Expected/required result
- PASS means reg-free COM activation works for this DLL when the **client process** controls the activation context.
- PASS does **not** mean IE can discover/load this BHO or DocObject.

## CI result
- Pending in this phase commit; see workflow run linked in `PHASE_7_5_3B_FINAL_REPORT.md` after execution.

## Constraints respected
- No registry writes.
- No HKCU/HKLM changes.
- No admin/UAC/ASR/policy bypass.

