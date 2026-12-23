# CEF Process Architecture (Phase 7.3D.3)

**Date:** 2026-12-23  
**Status:** DESIGN ONLY

## 1. Process model

```text
Genuine IE frame/tab process (existing)
  └─ ReB0rn DocObject/Host (in-process COM, HKCU)  [blocked until C.3 evidence]
       └─ controls/launches ReB0rn CEF host process (per-user, sandboxed bootstrap)
            ├─ Browser process (main CEF process)
            ├─ Renderer subprocess(es) (sandboxed by CEF)
            ├─ GPU subprocess (sandboxed)
            ├─ Network/utility subprocesses (sandboxed)
            └─ Named pipe IPC endpoint (per-user ACL)
```

C2 reference: bootstrap.exe renamed as host exe loads DLL (`RunWinMain`) and passes `sandbox_info` to CEF.

## 2. Renderer/browser process creation

- `VegaProcess::launch()` (currently guarded) will be extended in Phase 7.3E to launch only a **verified** `IERebornRenderer.exe` (bootstrap) from `%LOCALAPPDATA%\IE-Reborn\bin\<arch>\`.
- Command line (planned, constrained): exe path + ReB0rn-controlled args (`--reborn-pipe=...`, `--reborn-tab=...`, `--reborn-session=...`, `--reborn-profile=...`, initial URL/token as designed). No user-controlled raw command-line passthrough.
- **No `--no-sandbox`.** No `--disable-gpu-sandbox`. No insecure debug flags by default.
- Use `CreateProcessW` with explicit application path; inherit handles only as required (none for pipe security by default); set working directory to runtime/bin dir.

## 3. Parent-child relationships

- ReB0rn host is parent/owner of the CEF browser process.
- CEF browser process spawns Chromium subprocesses using same executable + sandbox bootstrap.
- IE does not directly launch CEF subprocesses.

## 4. Monitoring / crash detection

- Store process HANDLE/PID in `RendererRecord`.
- `VegaHost::poll()` calls `GetExitCodeProcess` (already implemented in `VegaProcess::poll_exit`).
- On unexpected exit: mark `Crashed`, emit `on_crash(tab_id, exit_code)`, detach child HWND, close handles.
- Crash recovery policy (design): bounded restart count (e.g. max N within window) per tab/session; on repeated crash stop retrying and surface error. No infinite crash loop.
- Startup timeout: if Running not signaled within `startup_timeout_ms`, terminate and mark failed.

## 5. Graceful shutdown

- Preferred: send authenticated `Shutdown` bridge message; wait `shutdown_timeout_ms`.
- Fallback: `CloseBrowser`/window close.
- Last resort: `TerminateProcess` (already present) only after timeout; record forced termination.

## 6. Multiple-tab isolation

- One CEF browser instance per IE tab (logical tab id = `tab_id`).
- Each tab gets its own pipe name and profile/cache subdirectory.
- Browser instances may share CEF process model internally; ReB0rn isolation boundary is per-tab identity/ticket/pipe/profile.
- For stronger isolation, future option is one profile/browser context per tab (default design) or strict storage partitioning.

## 7. Per-user permissions

- Process runs as normal user token (no elevation).
- Profile/cache/log dirs created under `%LOCALAPPDATA%\IE-Reborn` with user-owned ACLs.
- Named pipe ACL restricts to current user SID (design requirement; implementation later).
- No machine-wide services, no HKLM.
