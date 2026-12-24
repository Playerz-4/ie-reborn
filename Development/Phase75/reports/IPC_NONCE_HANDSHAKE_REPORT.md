# IPC Nonce / Handshake Report (Phase 7.5.3A)

## Handshake
1. Server accepts pipe connection, derives OS client identity, and rejects unauthorized/duplicate-PID clients.
2. Server generates `session_id` and 32-byte `server_nonce` (CNG `BCryptGenRandom`).
3. Server sends `kSessionInit` containing `server_nonce` + DPAPI-protected session key blob.
4. Client unprotects session key with `CryptUnprotectData` (user context), generates 32-byte `client_nonce`.
5. Client computes HMAC-SHA256 over transcript:
   `server_nonce || client_nonce || session_id(u64 LE) || client_pid(u32 LE) || client_session_id(u32 LE) || client_sid || "\\n" || image_path || "\\n" || pipe_name`
   using the DPAPI-protected session key.
6. Client sends `kSessionAuth` (`client_nonce + hmac`).
7. Server recomputes expected HMAC using OS-derived identity and constant-time comparison; on success sends `kSessionReady`.

## Replay / freshness
- `NonceReplayGuard` stores consumed `(server_nonce, client_nonce)` pairs with expiry (`nonce_replay_ttl_ms`, default 600000ms) and rejects replay.
- Expired challenges/sessions are rejected (`auth_timeout_ms`, `session_ttl_ms`).
- Session IDs are marked expired on session teardown (`cleanup()`), not on successful auth, preventing rejection of live session messages.
- `MarkSessionExpired(session_id, now)` stores `now + ttl`; `IsSessionExpired` returns true while `now < stored`.

## Cryptography
- Randomness: CNG `BCryptGenRandom` (`BCRYPT_USE_SYSTEM_PREFERRED_RNG`).
- DPAPI: `CryptProtectData` / `CryptUnprotectData`, `CRYPTPROTECT_UI_FORBIDDEN`; no embedded secrets.
- HMAC: BCrypt SHA-256 HMAC (`BCRYPT_SHA256_ALGORITHM`, `BCRYPT_ALG_HANDLE_HMAC_FLAG`).
- Secret cleanup: `SecureZeroMemory` via `SecureClear`.

## Evidence
- `Phase75IpcAuthTests` covers valid handshake, invalid nonce/key response, expired nonce, replay/old-session rejection, and duplicate connection rejection.
- CI: https://github.com/Playerz-4/ie-reborn/actions/runs/51565447881 (x86+x64 pass).

## Limitation
- This is local same-user proof-of-possession bound to OS pipe identity and DPAPI user context, not a remote mutual-auth protocol.
