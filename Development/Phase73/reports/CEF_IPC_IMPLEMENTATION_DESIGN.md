# CEF IPC Implementation Design (Phase 7.3D.3)

**Date:** 2026-12-23  
**Status:** DESIGN ONLY — **Authenticated IPC NOT implemented/tested**

## 1. Goals

- Per-user, local-only control channel between ReB0rn Host and CEF renderer process.
- Enforce `BridgeProtocol` message types/directions.
- Bind navigation to single-use tickets.
- No unrestricted filesystem/registry/command execution.

## 2. Transport

- Windows named pipe, per session/tab: `\\.\pipe\reborn-<session>-<tab>`.
- Server: ReB0rn Host (trusted side). Client: launched renderer process.
- Byte mode or message mode with explicit framing; UTF-8 JSON or length-prefixed payload (implementation choice). Max message size enforced (e.g. 16-64 KB; reject larger).

## 3. Authentication / authorization (required before "authenticated IPC" claim)

Planned checks:
1. **Pipe DACL/SDDL**: current user SID access only.
2. **PID check**: `GetNamedPipeClientProcessId` returns expected renderer PID.
3. **Identity token**: random per-renderer nonce issued at launch, presented in `Hello`.
4. **Tab/renderer binding**: `tab_id` and `renderer_id` must match host-issued identity.
5. **Ticket validation**: `Navigate` requires valid single-use ticket.

Until these are implemented and tested in runtime, status remains **NOT authenticated IPC**.

## 4. Message schema (extends BridgeProtocol)

Existing required fields: `type`, `tab_id`, `renderer_id`, `request_id`; `url` for URL-bearing messages; `ticket_id` for Navigate.

Planned additions (additive/backward-compatible):
- `protocol_version`
- `nonce`/`auth_token` (hello only)
- `timestamp_ms`
- `can_go_back` / `can_go_forward` (optional status)
- `error_code`

Direction rules remain:
- Host -> Renderer: `Navigate, Back, Forward, Refresh, Stop, Shutdown, Ack, Error`
- Renderer -> Host: `UrlChanged, TitleChanged, LoadStarted, LoadFinished, LoadFailed, PopupRequest, DownloadRequest, Ack, Error`

## 5. Request/response and timeout

- Every command carries `request_id`.
- Host tracks pending requests with timeout (`startup_timeout_ms`/navigation timeout).
- `Ack/Error` correlated by `request_id`.
- Timeout => mark degraded/crashed per policy; no busy-loop polling.

## 6. Validation

- Schema/type validation (`BridgeProtocol::validate`).
- Direction validation (`is_renderer_to_host_allowed`/`is_host_to_renderer_allowed`).
- Ticket validation for Navigate.
- URL normalization/allowlist in Router before ticket issuance.
- Drop and log invalid messages; do not crash host.

## 7. Failure handling

| Failure | Action |
|---|---|
| Pipe connect timeout | startup failure -> `Crashed`/`Stopped`, cleanup |
| Malformed message | reject, count, disconnect on threshold |
| Identity mismatch | disconnect, mark compromised/failed |
| Replayed ticket | reject navigation |
| Renderer exit | detect via process poll, detach HWND, emit crash |

## 8. Implementation notes (Phase 7.3E)

- Reuse `Bridge` class as transport abstraction; replace source-only send/receive stubs.
- Keep validation logic shared/testable (C++ and Python policy tests already exist).
- Add OS pipe implementation behind narrow interface for unit testing.
