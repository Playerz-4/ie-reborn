# CEF Per-User Data Design (Phase 7.3D.3)

**Date:** 2026-12-23  
**Status:** DESIGN ONLY

## 1. Root

All runtime data under user profile only:

```text
%LOCALAPPDATA%\IE-Reborn\
  bin\x86\
  bin\x64\
  runtime\cef\...
  profiles\
    <session-or-tab-profile>\
  cache\                (optional; may be under profile)
  logs\
  config\
```

No HKLM, no Program Files install, no machine-wide service.

## 2. Directory purpose

| Path | Purpose |
|---|---|
| `bin\<arch>\` | ReB0rn executables/DLLs (host, BHO/DocObject DLLs when authorized) |
| `runtime\cef\<arch>\` | CEF runtime files (libcef, pak, locales, icudtl, snapshots, etc.) |
| `profiles\<id>\` | CEF `root_cache_path`/profile data (cookies, storage, prefs) |
| `cache\` or profile cache | Browser cache if separated |
| `logs\` | Host/CEF/bridge logs |
| `config\` | Per-user JSON/config state (non-secret) |

## 3. Profile separation

- Default: one profile per tab identity or controlled shared profile mode; decision recorded in config.
- Profile path passed via CEF settings / command args; never shared with system browser profiles.
- Ticket/tab IDs prevent cross-tab navigation command confusion.

## 4. Cache/cookie/storage

- CEF cache_path/root_cache_path under per-user profile.
- No Protected Mode bypass; runs as normal user.
- Cookies/storage persist within profile unless user clears data.

## 5. Logs / crash / temp

- Logs: `%LOCALAPPDATA%\IE-Reborn\Logs\` (host, renderer, cef debug log when enabled).
- Crash dumps: only if explicitly enabled and stored per-user; default off/minimal.
- Temp files: use per-user temp subdir and clean on startup/shutdown.

## 6. Cleanup / uninstall

- Uninstall removes only `%LOCALAPPDATA%\IE-Reborn` owned files and HKCU keys created by explicit authorized registration.
- No HKLM cleanup required.
- Active processes must be shut down before file removal.

## 7. x86/x64

- Separate bin/runtime directories by arch.
- x86 IE tab process requires x86 BHO/DocObject DLL; host/CEF arch selection must match embedding context.
- Do not mix x86/x64 DLLs in same directory.
