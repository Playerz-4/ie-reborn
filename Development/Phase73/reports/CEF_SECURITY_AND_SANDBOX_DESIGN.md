# CEF Security and Sandbox Design (Phase 7.3D.3)

**Date:** 2026-12-23  
**Status:** DESIGN ONLY — no implementation/testing

## 1. Hard security constraints (non-negotiable)

- Chromium/CEF sandbox **enabled**. Never pass `no_sandbox=1` and never use `--no-sandbox` / `--disable-gpu-sandbox`.
- No Protected Mode bypass. No Defender bypass. No school security-policy bypass.
- No unnecessary administrator privileges. No machine-wide install. No HKLM.
- No Jade GPL-3.0 code.

## 2. CEF sandbox initialization (design)

- Use CEF M138+ bootstrap model (proven in C2):
  - Same executable for browser and subprocesses (`browser_subprocess_path` empty).
  - `IERebornRenderer.exe` is renamed `bootstrap.exe`; it loads `IERebornRenderer.dll` and passes `sandbox_info`.
  - Call `cef_sandbox_info_create()` in executable/bootstrap context (not separate untrusted DLL path).
  - Pass `sandbox_info` to both `CefExecuteProcess()` and `CefInitialize()`.
- `CefSettings.no_sandbox = 0`.
- Build flag `CEF_USE_BOOTSTRAP` and CMake guard rejecting `USE_SANDBOX=OFF` (same as C2 pattern).

## 3. Subprocess configuration

- Allow CEF to spawn its standard sandboxed process types (renderer/GPU/network/utility) using the same executable.
- No custom command-line flags that weaken sandbox or disable security checks.
- No remote debugging port by default.
- Process handles monitored by host; unexpected exits marked crashed.

## 4. Process permissions / isolation

- Normal user token, no elevation.
- Per-tab browser identity and profile path under `%LOCALAPPDATA%\IE-Reborn\Profiles\...`.
- Crash in one tab/process context handled by host without disabling sandbox globally.
- Renderer commands are limited by `BridgeProtocol` allowlist; no filesystem/registry command types.

## 5. Named pipe ACL / client PID verification (design, not implemented)

**Not implemented or tested — do not claim authenticated IPC.**

Planned OS-level controls:
1. **Per-user pipe name**: `\\.\pipe\reborn-<session>-<tab>` (or session-routed equivalent) including unpredictable session component.
2. **ACL/SDDL**: create named pipe with security descriptor allowing only current user SID (and required SYSTEM/owner as needed for creation) — deny other users. Use `SECURITY_ATTRIBUTES`/SDDL on `CreateNamedPipeW`.
3. **Client PID verification**: after `ConnectNamedPipe`, call `GetNamedPipeClientProcessId()`; verify PID matches expected child process or validate owning process token SID equals current user and process is the launched renderer.
4. **Handshake token**: host generates random nonce passed only to launched process (e.g. inherited handle/env not required; prefer command arg or initial handshake over restricted pipe) and requires matching hello.
5. **Message limits**: max frame size, UTF-8/UTF-16 validation, schema validation, timeout.

## 6. Ticket validation

- Navigation requires single-use ticket issued by `TicketStore` and validated by host before `BridgeProtocol` Navigate send.
- Ticket must match tab, URL, expiry, and unused state.
- Renderer cannot issue or replay tickets.

## 7. Crash isolation

- Renderer crash -> host detects exit code, detaches HWND, marks tab `Crashed`, emits event.
- Other tabs remain unaffected.
- Bounded restart policy; no infinite respawn loop.

## 8. Threats / mitigations (summary)

| Threat | Mitigation (design) |
|---|---|
| Malicious local process connects to pipe | Per-user ACL + PID/SID verification + nonce (future) |
| Renderer requests arbitrary navigation | Ticket validation + URL normalization + host-side policy |
| Sandbox bypass attempt | No `--no-sandbox`; bootstrap model; no disabled security flags |
| Privilege escalation | No admin/HKLM/service; per-user dirs only |
| IPC flooding/malformed data | Size limits, schema validation, timeout, drop invalid |
