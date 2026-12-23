# Bing Suggestions Implementation (Phase 7.4)

**Date:** 2026-12-23

## Investigation / constraints

- Microsoft `SuggestionsURL` / `SuggestionsURL_JSON` docs describe IE search-scope suggestion URL templates (per-user/provider config). The old IE11 Bing endpoint behavior is not assumed as a supported modern public contract.
- Microsoft Bing Autosuggest API (`bing-autosuggest/overview`) requires an API subscription key (`Ocp-Apim-Subscription-Key`) and is not a drop-in replacement for IE's old unauthenticated suggestion endpoint.
- No API key is embedded in source/binaries. No undocumented endpoint is hardcoded as officially supported.

## Implemented

- `SuggestionsParser` supports OpenSearch JSON suggestions format and tolerant Bing-autosuggest-shaped `displayText` extraction (for controlled tests / future keyed integration).
- `SearchProvider` stores configurable `suggestions_url_template` + `suggestions_format`.
- Default Bing provider has **no** suggestions URL configured by default (avoids unverified/unauthenticated endpoint claim).

## Not verified

- Live Bing suggestions endpoint: NOT VERIFIED.
- Real network Bing Autosuggest call with key: NOT IMPLEMENTED/NOT TESTED (no key).

## Required for live Bing suggestions

- Provide a configured suggestions endpoint and (for Bing Autosuggest API) a user-supplied API key via secure per-user configuration mechanism (not implemented in this phase).
