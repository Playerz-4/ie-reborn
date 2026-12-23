# Search Provider Architecture (Phase 7.4)

**Date:** 2026-12-23

## Components (Phase73E backend)

- `src/search/SearchProvider.*` — provider model (id/name/search_url_template/suggestions_url_template/suggestions_format/icon_url/enabled/is_default) + validation.
- `src/search/SearchProviderManager.*` — add/edit/remove/select/set default/validate/persist/load; per-user config file (`%LOCALAPPDATA%\IE-Reborn\SearchProviders.cfg`); defaults: Bing/Google/DuckDuckGo.
- `src/search/SearchUrl.*` — `{searchTerms}` substitution + URL encoding + http/https/file validation.
- `src/search/OpenSearchParser.*` — minimal OpenSearch 1.1 XML import (ShortName, text/html Url template, suggestions JSON Url). Untrusted input validated.
- `src/search/SuggestionsParser.*` — OpenSearch JSON suggestions parser (`["query",["s1"...]]`) and Bing-autosuggest-shaped `displayText` extraction.
- `src/search/SuggestionsDropdownModel.*` — dropdown state (query/loading/open/selection/error/stale guard, Up/Down wrap, selected-or-query).
- `src/search/SearchController.*` — builds/validates provider URL and submits via existing `BrowserNavigationController` (real CEF navigation).

## Integration point

Search submission uses existing `BrowserNavigationController` -> real CEF browser navigation. No second browser engine.

## Not implemented in this slice

- Genuine IE toolbar search box integration (Phase73E has no IE UI).
- Live Bing suggestions network call/endpoint verification (no key; no undocumented endpoint hardcoded).
- Win32 Add-Provider UI window / IE gallery replacement UI (backend/import primitives only).
