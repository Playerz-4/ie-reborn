# Authenticated IPC IE Integration (Phase 7.5.3D)

## Existing security properties preserved (Phase 7.5.3A)
- User-only named pipe DACL + remote-client rejection.
- PID/SID/session identity verification (OS-derived).
- Nonce/session/HMAC-SHA256 authentication.
- Replay/correlation protection, strict message validation.
- No unauthenticated fallback.

## Software integration added
- Phase75C host publishes per-user DPAPI bootstrap (`%LOCALAPPDATA%\IE-Reborn\ipc_bootstrap_v1.bin`) containing pipe name + protected key; deleted on shutdown. No registry writes.
- RebornBHO has bootstrap-based `EnsureIpcBridgeLocked()` helper (creates default router if needed; starts BhoIpcBridge) but automatic SetSite invocation is not enabled in this pass; host publishes bootstrap.

## Runtime evidence
- Controlled local client -> real Phase75C host authenticated IPC smoke: **PASS** on CI (Phase 7.5.3C run 51588587693, x86+x64).
- Genuine IE-originated BHO IPC request: **NOT TESTED/BLOCKED** (genuine BHO activation blocked).

## Honest status
- Genuine IE -> authenticated IPC -> CEF host chain: **PARTIAL (software wired) / NOT TESTED (genuine IE origin)**.

