# CEF Host x86/x64 Build Report (Phase 7.3E.4)

**Date:** 2026-12-23  
**Run:** https://github.com/Playerz-4/ie-reborn/actions/runs/51352998848 (SUCCESS)  
**Branch:** `phase73e1-cef-dependency`  
**Commit:** `4155dc8`

## Matrix

| Arch | CEF SHA256 | Build | Unit tests | Runtime smoke | Result |
|---|---|---:|---:|---:|---|
| x86 | `0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C` PASS | PASS | PASS (lifecycle+host layout+browser manager) | PASS | PASS |
| x64 | `F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE` PASS | PASS | PASS (lifecycle+host layout+browser manager) | PASS | PASS |

## Evidence

- x64: `host_layout_tests: PASS`, `browser_manager_tests: PASS`, browser smoke `PASS: 2 host HWNDs, 2 CEF browsers (ids 1,2), parent-child HWND verified, resize verified (984x711), visibility toggled, focus calls ok, independent close/cleanup verified, JS title observed`.
- x86: same PASS evidence.

## Notes

- Initial E.4 CI failure was workflow wiring (host layout test not built) fixed in `4155dc8`; final run passed.
- Sandbox/bootstrap ON, no `--no-sandbox`, no registry writes.
