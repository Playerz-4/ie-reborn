# Search Security and Privacy Report (Phase 7.4)

**Date:** 2026-12-23

## Security

- No API keys embedded in source/binaries.
- No credentials stored.
- No undocumented Bing endpoint hardcoded as officially supported.
- Provider/OpenSearch URLs validated (http/https; file allowed only for controlled local/test URL builder path); unsupported schemes rejected.
- Imported OpenSearch descriptions treated as untrusted; no code download/execution.
- Search submission uses selected provider template only.
- Per-user config storage only (`%LOCALAPPDATA%\IE-Reborn\...`); no registry/admin.

## Privacy

- No live search/suggestion queries sent in CI tests (controlled local pages only).
- When configured in future, queries would be sent only to selected provider/suggestions endpoint; this must be documented in UI/settings.
- No unnecessary query logging added.

## Limitations

- No secure key storage/config UI for Bing Autosuggest API implemented.
- No network request isolation policy beyond using existing CEF/browser path; live endpoint behavior not verified.
