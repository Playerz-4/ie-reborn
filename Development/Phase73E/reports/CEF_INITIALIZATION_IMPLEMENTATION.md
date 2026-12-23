# CEF Initialization Implementation (Phase 7.3E.2)

**Date:** 2026-12-23  
**Scope:** CEF 156 lifecycle implementation only. No browser creation. No navigation. No registry writes.

## Implemented components

- `src/cef/CefLifecycleManager.h/.cpp`
  - `LifecycleState` enum: `UNINITIALIZED -> CONFIGURING -> INITIALIZING -> INITIALIZED -> SHUTTING_DOWN -> SHUTDOWN` (+ `ERROR`).
  - `LifecycleConfig` (subprocess path, cache/root_cache, log, locales/resources, sandbox flag).
  - `MakeDefaultLifecycleConfig(module_dir)` defaults to per-user `%LOCALAPPDATA%\IE-Reborn\Phase73E` (via `LOCALAPPDATA` env / safe fallback), sandbox enabled.
  - `ValidateLifecycleConfig()` rejects sandbox-disabled, missing cache/root_cache, and invalid cache/root relationship.
  - `LifecycleStateMachine` enforces legal transitions; rejects duplicate init, shutdown-before-init, invalid transitions, reinit-after-shutdown.
- `src/cef/CefRuntime.h/.cpp`
  - Real CEF wrapper (links CEF). Owns configure/execute-subprocess/initialize/shutdown.
  - Uses `CefExecuteProcess()` before browser-process initialization.
  - Uses `CefInitialize()` / `CefShutdown()` (CEF 156 API).
  - Validates sandbox_info presence, config, required resources (`icudtl.dat`), per-user dirs.
  - Never creates a browser window and never navigates.
- `src/host/Phase73EHostMain.cpp`
  - Console host/subprocess entry point.
  - Calls `CefExecuteProcess` first (subprocesses exit immediately with CEF code).
  - Supports `--lifecycle-smoke` (real init+shutdown, no browser), `--print-config`, `--help`.
  - Refuses to run if sandbox info is null.
- `tests/lifecycle_state_tests.cpp`
  - Unit tests for state machine/config validation (no CefInitialize).

## CEF settings

- `no_sandbox = 0` (sandbox enabled; config rejects disabled).
- `browser_subprocess_path`: empty by default (current exe) or explicit path when configured.
- `cache_path`: `%LOCALAPPDATA%\IE-Reborn\Phase73E\cache` (per-user).
- `root_cache_path`: `%LOCALAPPDATA%\IE-Reborn\Phase73E` (per-user).
- `log_file`: `%LOCALAPPDATA%\IE-Reborn\Phase73E\phase73e_cef.log`.
- `locales_dir_path` / `resources_dir_path`: module directory (CEF layout).
- `multi_threaded_message_loop = 0`.

## Not implemented (by scope)

- No `CefBrowserHost::CreateBrowser*`.
- No URL navigation.
- No HWND embedding/tabs/UI.
- No authenticated IPC.
- No BHO/ActiveX registration.
- No registry writes.
