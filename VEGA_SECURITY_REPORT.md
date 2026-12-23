# Vega Security Report (Phase 7.3D)

**Status: SOURCE-LEVEL CONSTRAINTS VERIFIED; RUNTIME SECURITY UNVERIFIED (no renderer executed)**

## Enforced in source/policy
- `VegaConfig.sandbox_enabled` must be `true`; `VegaHost::configure()` rejects `false`; `VegaProcess::launch()` rejects `false`. `--no-sandbox` forbidden.
- Per-user paths only: `%LOCALAPPDATA%\IE-Reborn\...` for install/profiles; pipe name scoped by session/tab; `HKCU` only for any future COM registration (no HKLM).
- No admin elevation, no Protected Mode bypass, no Windows security policy modification.
- IPC message types contain no filesystem/registry/unrestricted command operations; direction checks restrict renderer messages to notifications/acks.
- Single-use ticket enforcement at host/navigation boundary (`TicketStore`, `ipc_policy.validate_navigation_request`): expired, replayed, mismatched, invalid tickets rejected in tests.
- No Jade GPL-3.0 code copied; no Vega binary downloaded or launched.

## Security NOT yet proven (must remain UNVERIFIED)
- OS named-pipe ACL/SDDL and client process identity validation (no pipe exists yet).
- Chromium sandbox behavior with actual Vega binary (no binary launched).
- Process creation argument safety / command injection resistance in real `CreateProcessW` path (disabled).
- Crash/watchdog behavior under real process exit.
- Focus/keyboard isolation in IE embedding.

## Policy compliance note
Phase 7.3C runtime activation remains blocked by IT-managed Defender ASR policy (Event 1121); no attempt was made to bypass it.
