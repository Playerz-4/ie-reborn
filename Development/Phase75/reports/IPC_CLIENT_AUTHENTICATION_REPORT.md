# IPC Client Authentication Report (Phase 7.5.3A)

## Identity source (OS-derived, not client-claimed)
`IpcIdentity.cpp` / server handshake obtains client identity from the connected pipe handle:
- `GetNamedPipeClientProcessId` -> PID.
- `GetNamedPipeClientSessionId` -> session ID (authoritative for pipe connection).
- `OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION)` for the PID.
- `OpenProcessToken` + `GetTokenInformation(TokenUser)` -> SID string.
- `QueryFullProcessImageNameW` -> executable image path.

The server rejects missing identity and validates:
- client SID == server user SID.
- client session == server session (when available).
- optional exact PID pin (`allowed_pid`, default 0/disabled).
- optional executable image allowlist (`allowed_image_paths`, default empty = any image of same user).

## Explicitly not trusted
- No client-provided PID/SID/image/session fields are used for authorization.
- `kSessionAuth` payload contains only `client_nonce` + HMAC; no identity claims.

## Duplicate connection policy
- Default: reject second authenticated session from same OS client PID (`reject_duplicate_pid=true`).
- Counter: `duplicate_connections` incremented on rejection.
- Test harnesses that intentionally run multiple same-process clients can disable this policy (`Phase75IpcNavigationTests`), while `Phase75IpcAuthTests` validates default rejection.

## Access control / rights
- Pipe DACL grants GenericAll only to current user SID.
- Named pipe uses `PIPE_REJECT_REMOTE_CLIENTS`.
- Bootstrap DPAPI blob uses `CRYPTPROTECT_UI_FORBIDDEN`; unprotect happens in user context.

## Limitations (documented)
- PID is OS-reported at handshake; PID reuse after process exit is a theoretical TOCTOU window. SID/session/image checks and same-user pipe DACL constrain exposure.
- Executable image path is best-effort; optional allowlist is supported.
- No claim of kernel-level anti-spoofing beyond available Windows named-pipe/process/token APIs.
- No admin/service hardening, no driver, no ETW/ASR bypass.

## Verification
- `Phase75IpcAuthTests`: valid client accepted; wrong-SID path denied by SDDL test in named-pipe suite; wrong PID/image policy checked by code path; unauthorized pre-auth navigation rejected.
- CI: https://github.com/Playerz-4/ie-reborn/actions/runs/51565447881 (x86+x64 pass).
