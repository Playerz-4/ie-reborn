# Renderer Per-User Deployment Comparison (Phase 7.3D.2)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY

## Target layout (policy)

```text
%LOCALAPPDATA%\IE-Reborn\
  bin\x86\...
  bin\x64\...
  Profiles\...
  Cache\... (optional/per-profile)
  Logs\...
```

No HKLM, no admin elevation, no machine-wide services/install.

## Comparison

| Item | CEF 156 | Newer CEF | Direct Chromium Content API |
|---|---|---|---|
| Renderer binary placement | `%LOCALAPPDATA%\IE-Reborn\bin\<arch>\` copy of Release runtime + bootstrap exe. FEASIBLE. | Same. | Same, but artifact set is self-defined. |
| Runtime dependencies | CEF required files (`libcef.dll`, `chrome_elf.dll`, `icudtl.dat`, snapshots, pak/locales, etc.) per README. VERIFIED. | Same pattern, versions differ. | Chromium build outputs; must determine required runtime set. HIGHER risk. |
| Profile directories | Per-user/per-tab under `%LOCALAPPDATA%\IE-Reborn\Profiles\...` (CEF `root_cache_path`/`cache_path`). FEASIBLE (ESTIMATE). | Same. | Same via `user-data-dir`/profile path handling. |
| Cache directories | Inside profile or dedicated per-user cache dir. FEASIBLE. | Same. | Same. |
| Updates | Manual/user-scope replace of owned files; no machine updater. FEASIBLE. | Same. | Same but larger payloads. |
| Uninstall | Delete `%LOCALAPPDATA%\IE-Reborn` owned files and HKCU keys (if any authorized). FEASIBLE. | Same. | Same. |
| x86/x64 compatibility | Both supported; local/CI evidence for 156 x86+x64. VERIFIED. | Expected, but must confirm selected branch artifacts. | Possible but doubles build cost. |
| No admin/HKLM/service | Yes. VERIFIED pattern in C2. | Yes. | Yes. |
| CI packaging | Existing C2 workflow downloads/pins/verifies CEF 156 and packages Release dir. VERIFIED. | Needs updated URLs/SHA256s. | Would need full Chromium build infra or custom artifact pipeline. |

## Verdict

CEF 156 is the most deployment-ready per-user baseline today. Newer CEF is similar but requires re-pinning. Direct Content API is feasible in theory but operationally heavy.
