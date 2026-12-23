# Bookmark Regression Test Report (Phase 7.3E.6)

**Date:** 2026-12-23

## Added tests

`tests/bookmark_navigator_tests.cpp`:
- URL validation (https valid, missing, javascript invalid, malformed space)
- Unknown browser ID rejected
- Shutdown rejected
- Null navigation controller handled

Runtime smoke extensions (`BrowserSmokeTest.cpp`, real CEF):
- open valid file:// bookmark (existing valid bookmark case)
- multiple consecutive bookmark opens
- bookmark after back/forward
- bookmark while another page is loading (race-safe, no crash)
- missing URL bookmark
- malformed URL bookmark
- invalid scheme bookmark
- HTTP bookmark request accepted
- HTTPS bookmark request accepted
- two independent browser instances (bookmark on instance 2 does not affect instance 1)
- bookmark on closed browser instance rejected
- bookmark after host window destroyed rejected

Existing lifecycle/browser/host/navigation tests preserved.
