# Classic Suggestions Dropdown Report (Phase 7.4)

**Date:** 2026-12-23

## Implemented (model/behavior)

`SuggestionsDropdownModel`:
- Set loading state per query.
- Set suggestions (ignored if query stale).
- Set error (ignored if stale).
- Close/clear.
- Move selection Up/Down with wrap.
- Selected-or-query resolution for Enter.

## Not implemented

- Actual classic IE Aero/Win32 dropdown rendering inside genuine IE search box.
- Real async network suggestions fetcher with debounce/cancel wired to live endpoint.

## Tests

`suggestions_parser_tests` includes dropdown model behavior: PASS (x86/x64).
