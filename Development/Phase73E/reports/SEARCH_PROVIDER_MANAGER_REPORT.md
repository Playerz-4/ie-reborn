# Search Provider Manager Report (Phase 7.4)

**Date:** 2026-12-23

## Implemented

- Add provider (validates, rejects duplicate id).
- Edit provider (validates, preserves id).
- Remove provider.
- Set default provider.
- Get/list providers.
- Per-user persistence to file (`DefaultConfigPath()` under `%LOCALAPPDATA%\IE-Reborn\SearchProviders.cfg`); no registry/admin.
- Defaults loaded: Bing (`https://www.bing.com/search?q={searchTerms}`), Google, DuckDuckGo.

## Validation

- Name required.
- Search template must contain `{searchTerms}` and resolve to valid http/https URL.
- Suggestions URL (optional) must contain `{searchTerms}` and be valid when present.
- Suggestions format required when suggestions URL set.
- Icon URL validated when present.

## Tests

`search_provider_manager_tests`: PASS (x86/x64) — defaults, add/edit/remove/default, invalid template rejection, save/load round trip.
