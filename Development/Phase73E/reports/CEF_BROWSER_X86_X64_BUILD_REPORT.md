# CEF Browser x86/x64 Build Report (Phase 7.3E.3)

**Date:** 2026-12-23  
**Run:** https://github.com/Playerz-4/ie-reborn/actions/runs/51348370261 (SUCCESS)  
**Branch:** `phase73e1-cef-dependency`  
**Commit:** `d8b8c4f`

## Matrix

| Arch | CEF package SHA256 | Build | Unit tests | Runtime browser smoke | Result |
|---|---|---:|---:|---:|---|
| x86 | `0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C` (PASS) | PASS | PASS (lifecycle + browser manager) | PASS | PASS |
| x64 | `F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE` (PASS) | PASS | PASS (lifecycle + browser manager) | PASS | PASS |

## Steps (both arches)

- CEF SHA256 + version macros (156.0.35 / 8078.149): PASS
- CMake configure: PASS
- Build `Phase73ECefCheck`, `Phase73ELifecycleStateTests`, `Phase73EHost`, `Phase73EBrowserManagerTests`: PASS
- Lifecycle unit tests: PASS
- Lifecycle runtime smoke (init/shutdown): PASS
- Browser manager unit tests: PASS
- CEF browser smoke (real browser creation, real HWND, controlled local page, JS title, independent close): PASS
- PE validation/artifacts: PASS

## Runtime smoke evidence

- x64: `browser_smoke_message=PASS: 2 browsers created (ids 1,2), controlled page loaded, JS title observed, independent close verified, host HWND used`
- x86: same PASS message

## Notes

- One fix applied during E.3: browser-manager guard order adjusted so init/shutdown checks run before HWND validation (unit test exposed); final CI passed.
- No `--no-sandbox`. No external navigation. No registry writes.
