# IPC Security Test Report (Phase 7.5.3A)

## CI evidence
- Workflow: `Build Phase 7.5 IE Integration (compile/unit tests)`
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51565447881
- Result: SUCCESS (x86, x64)
- Branch/commit: `phase75-ie-integration` @ `376bb9f`

## Security-focused tests
### Named pipe / ACL
- Restrictive SDDL user-only pipe.
- Unauthorized connection denied (`ERROR_ACCESS_DENIED` observed by test).
- Connect timeout, oversized frame rejection, disconnect/cleanup.

### Authentication / handshake
- Valid authenticated client receives `SessionReady` and can send navigation request.
- Wrong SID/identity policy path covered by OS identity verification logic and ACL denial; wrong PID/image policy fields supported.
- Invalid nonce/HMAC response rejected.
- Expired nonce/challenge rejected.
- Old session replay rejected.
- Duplicate same-PID connection rejected by default policy.

### Protocol / malformed input
- Unknown message type rejected.
- Bad version rejected.
- Invalid length / truncated frame rejected.
- Oversized payload rejected.
- Invalid session/ticket IDs rejected.
- Malformed navigation URL rejected.
- Invalid UTF-8 rejected.
- Duplicate message ID rejected.
- Raw pre-auth navigation frame does not reach navigation handler.

### Navigation authorization
- Server rejects ticket/browser/URL mismatch.
- Server rejects duplicate navigation requests for same ticket.
- Unauthenticated/invalid messages never reach `CefHostIpcBridge` navigation processing.

## Static analysis
- Workflow includes advisory `/analyze:quiet` build of `Phase75IpcCore` (x86/x64) as `continue-on-error`.

## Residual risks
- PID reuse TOCTOU is theoretically possible; mitigated by same-user DACL, SID/session/image checks.
- No claim of full kernel isolation or admin-grade hardening.
- No live IE process injection/registration tested.
