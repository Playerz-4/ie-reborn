# Bookmark URL Validation Report (Phase 7.3E.6)

**Date:** 2026-12-23

## Rules

- Accepts: `http://`, `https://`, `file://` (same supported scheme policy as navigation controller).
- Rejects: empty/missing URL, control chars/spaces (`<=0x20` or `0x7f`), unsupported schemes (e.g. `javascript:`), missing payload after scheme.

## Tests

Unit (`bookmark_navigator_tests`): valid https accepted; missing URL rejected; `javascript:` rejected; malformed space URL rejected.
Runtime smoke (real CEF): missing URL rejected, malformed URL rejected, invalid scheme rejected, HTTP bookmark accepted (navigation request started), HTTPS bookmark accepted (navigation request started), valid file:// bookmark navigated.

x86/x64 CI: PASS.
