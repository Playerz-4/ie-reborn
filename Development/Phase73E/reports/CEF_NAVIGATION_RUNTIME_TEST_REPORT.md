# CEF Navigation Runtime Test Report (Phase 7.3E.5)

**Date:** 2026-12-23
**Run:** https://github.com/Playerz-4/ie-reborn/actions/runs/51356924462 (SUCCESS)
**Commit:** `c5be1e5` (`phase73e1-cef-dependency`)

## Smoke test (actual CEF runtime, sandbox ON)

Controlled local `file:///` HTML pages (A/B) used; failed-nav test used `http://127.0.0.1:1/` (no external website dependency).

| Check | Result |
|---|---|
| Navigate to local page A | PASS |
| Navigate to local page B | PASS |
| Navigate back | PASS |
| Navigate forward | PASS |
| Reload current page | PASS |
| Stop active navigation (safe; post-stop nav verified) | PASS |
| Read current URL and title | PASS |
| Invalid URL rejected | PASS |
| Failed navigation error observed | PASS |
| Two independent browsers, no interference | PASS |
| Reject operations on closed browser | PASS |
| Clean shutdown after navigation | PASS |

Smoke message (both arches): `PASS: nav A->B->back->forward->reload->stop OK, URL/title tracked, invalid URL rejected, failed nav error observed, independent multi-browser nav ok, closed-browser nav rejected, resize/visibility/focus/cleanup ok (ids 1,2)`
