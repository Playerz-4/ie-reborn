# CEF Initialization Design (Phase 7.3D.3)

**Date:** 2026-12-23  
**Status:** DESIGN ONLY — no CEF downloaded/built/launched

## 1. Baseline (fixed by D.2)

CEF 156.0.35+gee5e2fa+chromium-156.0.8078.149 (branch 8078 Extended), Chromium 156.0.8078.149. Sandbox bootstrap model required (M138+).

## 2. Process entry / initialization sequence

Design uses C2-proven bootstrap pattern (ReB0rn-owned names):

1. **Executable entry**: `IERebornRenderer.exe` is `bootstrap.exe` renamed (CEF bootstrap). It loads `IERebornRenderer.dll` and calls exported `RunWinMain(HINSTANCE, LPWSTR, int, void* sandbox_info, cef_version_info_t*)`.
2. **Early subprocess dispatch (all processes)**:
   - `CefMainArgs main_args(hInstance);`
   - Optional app-specific `CefApp` for process handlers.
   - `int exit_code = CefExecuteProcess(main_args, app, sandbox_info);`
   - If `exit_code >= 0`, exit immediately (secondary process: renderer/GPU/network/utility).
3. **Browser-process only path** (`CefExecuteProcess` returned -1):
   - Resolve per-user paths (`%LOCALAPPDATA%\IE-Reborn\...`).
   - Build `CefSettings` (see below).
   - `CefInitialize(main_args, settings, app, sandbox_info)`.
   - Create initial browser/host window after initialization callback/context is ready.
   - Run message loop (`CefRunMessageLoop`) or external pump integration as chosen by host window mode.
   - On shutdown: close browsers -> wait for `DoClose`/`OnBeforeClose` -> `CefShutdown()`.

## 3. CefSettings (planned)

| Setting | Planned value | Rationale |
|---|---|---|
| `no_sandbox` | `0` | **Mandatory.** Never disable sandbox. |
| `multi_threaded_message_loop` | `0` initially | Deterministic integration with host HWND message loop (same as C2). Revisit only with evidence. |
| `windowless_rendering_enabled` | `0` initially | Native child HWND embedding via `HostWindowContract`; OSR only if required later. |
| `command_line_args_disabled` | `0` or controlled | Need controlled args for pipe/profile/tab; no unsafe user-controlled args. |
| `cache_path` / `root_cache_path` | per-user profile path | `%LOCALAPPDATA%\IE-Reborn\Profiles\<profile-id>\` |
| `log_file` | `%LOCALAPPDATA%\IE-Reborn\Logs\cef-<session>.log` | Per-user diagnostics |
| `log_severity` | WARNING (default), INFO for debug builds | Avoid noisy logs |
| `browser_subprocess_path` | empty | Must use same executable for sandbox (CEF requirement) |
| `locale` / `locales_dir_path` / `resources_dir_path` | module/runtime dir | CEF resource layout |
| `remote_debugging_port` | disabled by default | No exposed debug port unless explicitly authorized for dev |

## 4. Main-process responsibilities

- Own `VegaHost` lifecycle state machine.
- Validate navigation tickets before issuing `Navigate` to renderer.
- Create/destroy browser instances per tab.
- Host parent HWND (DocObject side) and apply bounds.
- Own authenticated named-pipe server endpoint (future implementation).
- Poll/watch renderer process exit and trigger crash recovery policy.

## 5. Shutdown / cleanup

Ordered shutdown:
1. Mark tab(s) `ShuttingDown`.
2. Send `Shutdown` bridge message (authenticated) and wait up to `shutdown_timeout_ms`.
3. Close CEF browsers (`CloseBrowser(force_close=false)` then true on timeout).
4. After all `OnBeforeClose`, call `CefShutdown()`.
5. Close pipe handles, detach child HWNDs (`HostWindowContract::detach_child`), release process handles.
6. Transition to `Stopped`.

Error handling:
- `CefInitialize` failure => log HRESULT/status, remain `Stopped`/`NotConfigured`, no silent fallback.
- Subprocess connect failure / timeout => `Crashed` state, visible error, no auto-disable of sandbox.
- Never retry with `--no-sandbox`.

## 6. Reuse / extension points

- Reuse: `VegaLifecycle` states/transitions, `VegaConfig` (extend additively), `VegaHost` event model.
- Extend additively (future): CEF settings path fields, runtime dir, log dir, browser-id map, pipe auth token.
- Do not rename/remove existing interfaces in implementation phase.
