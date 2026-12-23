# Vega Process Management Report (Phase 7.3D.4)

**Status: PARTIALLY IMPLEMENTED / SOURCE-ONLY (guarded launch, process identity naming, exit polling; no unverified renderer launched)**

## Implemented (`Development/Phase73/src/vega_host/VegaProcess.h/.cpp`)
- `build_pipe_name(cfg, tab_id)`: per-user/session/tab named pipe (`\\.\pipe\reborn-<session>-<tab>`).
- `build_profile_dir(cfg, tab_id)`: per-user profile directory under `%LOCALAPPDATA%\IE-Reborn\Profiles\profile-<tab>`.
- `launch(id, initial_url)`: **refuses** if `sandbox_enabled == false` or `vega_binary_path` empty; intentionally refuses launch until provenance/verification gate is established (phase 7.3D.1 unresolved). Planned `CreateProcessW` command line is documented in a disabled block; **never includes `--no-sandbox`**.
- `poll_exit(handle)`: `GetExitCodeProcess` -> `ProcessExit{exited, crashed, exit_code}`; invalid handle reported as crashed.
- `request_graceful_shutdown(pipe_name)`: TODO (needs authenticated bridge SHUTDOWN message).
- `terminate(handle)`: last-resort `TerminateProcess`.

## Startup failure handling
- `VegaHost::start_renderer()` transitions `Stopped -> Starting`, calls `launch`, and on failure returns to `Stopped` (returns false). `NotConfigured` cannot start.
- `VegaHost::poll()` closes handles and transitions to `Crashed` (emits `on_crash`) or `Stopped`.

## Security posture
- Chromium sandboxing required by config contract (`sandbox_enabled = true`), `--no-sandbox` forbidden, HKCU/AppData paths only, no admin, no Windows policy changes.

## Unverified
- Real `CreateProcessW` command line/flags, per-user ACL on child/pipe, crash recovery, resource cleanup on forced termination, and actual sandbox behavior remain UNVERIFIED (no binary launched).
