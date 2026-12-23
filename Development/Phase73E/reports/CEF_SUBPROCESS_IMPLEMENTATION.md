# CEF Subprocess Implementation (Phase 7.3E.2)

**Date:** 2026-12-23

## Entry-point structure

- `Phase73EHost.exe` is the host executable and also the subprocess entry point (standard CEF model).
- On startup it:
  1. Creates `CefScopedSandboxInfo` (sandbox enabled; fails closed if null).
  2. Configures `CefRuntime`.
  3. Calls `CefRuntime::ExecuteSubprocessIfNeeded()` which invokes `CefExecuteProcess(main_args, app, sandbox_info)`.
  4. If `CefExecuteProcess` returns `>= 0`, the process is a CEF subprocess and exits immediately with that code.
  5. Only the browser process continues to optional lifecycle smoke/init logic.

## Subprocess configuration

- `CefSettings.browser_subprocess_path` is configurable; default is empty (CEF uses current executable), which matches the single-exe host/subprocess layout.
- The same CEF binary/resource layout is copied beside `Phase73EHost.exe` by CMake (`COPY_FILES` for CEF binaries/resources).
- Sandbox is enabled (`USE_SANDBOX ON` in CMake; `CefScopedSandboxInfo` used; no `--no-sandbox`).

## Scope

- No renderer/browser-window launch.
- No site navigation.
- Subprocess handling is implemented structurally; real multi-process browser behavior is beyond E.2 (E.3+).
