# Bookmark x86/x64 Build Report (Phase 7.3E.6)

**Date:** 2026-12-23
**Run:** https://github.com/Playerz-4/ie-reborn/actions/runs/51363325725 (SUCCESS)
**Branch:** `phase73e1-cef-dependency`
**Commit:** `45bfcf0`

## Matrix

| Arch | Job | Build | Unit tests | Runtime smoke | Result |
|---|---|---:|---:|---:|---|
| x86 | 158689019261 | PASS | PASS (lifecycle, host layout, browser manager, navigation, bookmark) | PASS (exit 0) | PASS |
| x64 | 158689018817 | PASS | PASS (lifecycle, host layout, browser manager, navigation, bookmark) | PASS | PASS |

## Evidence

- x64: `bookmark_navigator_tests: PASS` and smoke message includes bookmark cases.
- x86: `bookmark_navigator_tests: PASS`, `BROWSER_SMOKE_EXIT_CODE=0`, `BROWSER_SMOKE_OUTCOME=success`.
- Existing checks preserved; sandbox ON; no `--no-sandbox`.
