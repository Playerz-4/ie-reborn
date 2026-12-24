# Per-User Deployment Report (Phase 7.5.3C)

## Target
- `%LOCALAPPDATA%\IE-Reborn\` (per-user; no admin elevation).

## Design
- Workflow/build produces standalone binaries + CEF runtime files in build output; deployment is copy-to-user-profile (no installer required for dev testing).
- No HKLM registration, no machine-wide install, no registry modifications.

## Runtime verification status
- Standard-user startup not executed in this workspace (no local CEF runtime/GUI session evidence captured here).
- CI verifies build on GitHub-hosted Windows runners (not a standard-user desktop deployment proof).

## Blockers / honest status
- Actual per-user deployment/startup on target machine: **NOT TESTED**.
- File ACL/profile/cache/log layout under `%LOCALAPPDATA%`: **PARTIAL** (design only).
