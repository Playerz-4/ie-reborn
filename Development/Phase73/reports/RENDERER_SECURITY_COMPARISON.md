# Renderer Security Comparison (Phase 7.3D.2)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY

## Comparison

| Security requirement | CEF 156 | Newer CEF (160/8195 Beta candidate) | Direct Chromium Content API embedder |
|---|---|---|---|
| Chromium sandbox enabled | YES (supported; C2 uses bootstrap + sandbox_info). VERIFIED. | YES (same sandbox model). VERIFIED by docs. | YES possible, but embedder must implement correctly. ESTIMATE/HIGH RISK. |
| Never `--no-sandbox` | Enforced in C2 CMake/workflow (`USE_SANDBOX ON`); must remain. VERIFIED. | Same requirement; enforce in build. | Must enforce; easy to regress during custom bootstrap. |
| No Protected Mode bypass | No IE Protected Mode changes required by CEF renderer process. VERIFIED by design. | Same. | Same. |
| No school/Defender policy bypass | No bypass needed; but ASR already blocked Phase73RegTest.exe (separate C.3 issue). VERIFIED constraint. | Same. | Same. |
| Secure renderer-host communication | Named pipe possible; auth/ACL/PID checks **NOT IMPLEMENTED** yet in Phase 7.3D (source-only). UNRESOLVED. | Same. | Same. |
| Authenticated IPC | Required future work: per-user SDDL, nonce/token, `GetNamedPipeClientProcessId`/SID checks, message validation, size limits. UNRESOLVED. | Same. | Same. |
| Per-user process/profile isolation | Feasible with per-user profile dirs and per-tab pipe names. VERIFIED design in Phase 7.3D. | Same. | Same, but more manual wiring. |
| No unnecessary admin privileges | Feasible (per-user install/run). VERIFIED for CEF 156 packaging pattern. | Same. | Same. |
| No machine-wide install | Feasible. | Same. | Same. |
| Named-pipe ACL / client PID verification | Windows supports named-pipe DACL/SDDL and `GetNamedPipeClientProcessId`; must be implemented. ESTIMATE (API available). | Same. | Same. |
| Supply-chain/update security | Pin CEF version + SHA256 (already done in C2 workflow). VERIFIED. | Must re-pin hashes for new version. | Must manage Chromium checkout pins/patches/SBOM yourself. HIGH burden. |

## Named pipe hardening plan (investigation note, not implementation)

Required before any real IPC claim:
- Create pipe with restrictive SDDL (current user/SID only; deny other users).
- Use random nonce + session/tab/renderer IDs in handshake.
- Verify client PID with `GetNamedPipeClientProcessId`, verify process owner SID/token matches expected user.
- Reject oversized/invalid JSON or framed messages; enforce timeouts.
- Bind navigation to single-use tickets (`BridgeProtocol` / `TicketStore`).
- Never expose filesystem/registry/command execution messages.

## Security verdict

All three can be secure **only if** ReB0rn implements IPC/auth correctly and keeps sandbox on. CEF 156 has the lowest security-integration risk because sandbox/bootstrap is already proven in C2. Direct Content API has highest implementation risk. Newer CEF is similar to 156 but untested in this repo.
