# IE Favorites Crash Investigation (Phase 7.5)

**Date:** 2026-12-23

## Original symptom

IE crashed-page notification when opening a bookmark (genuine IE context).

## Investigation

- Repo trace: only favorites-related path is C2 Development/companion/src/companion_ie_com.cpp PollLocationChanges() ("missed event / favorites path") — detects location URL changes missed by BeforeNavigate2, calls wb->Stop() then on_navigate_(url).
- Potential risk factors (not live-confirmed): stale COM pointer, re-entrancy, navigation during teardown, or Stop()/navigate race during Favorites-triggered navigation. No dump/stack/live reproduction captured.
- C2 is frozen; no modification made.

## Reproduction

NOT REPRODUCED in this environment/CI. No genuine IE interactive runtime test executed.

## Root cause

NOT LIVE-CONFIRMED. Trace points to C2 favorites fallback in genuine IE COM path.

## Recommendation

Separate scoped C2 investigation/fix with explicit authorization and genuine IE runtime debugging; keep Phase73E bookmark-safe controller for CEF-side bookmark opens.
