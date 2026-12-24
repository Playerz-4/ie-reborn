# IPC Architecture Implementation (Phase 7.5.3A)

## Scope
- Branch: `phase75-ie-integration` (HEAD `376bb9f` at report time).
- CI: https://github.com/Playerz-4/ie-reborn/actions/runs/51565447881 (success, x86+x64).
- Goal: authenticated named-pipe IPC from ReB0rn BHO to a CEF host process, without genuine IE registration/activation.

## Chain (single routing system)
`ReB0rn BHO -> Navigation Ticket (existing NavigationRouter) -> IPC Client -> Windows Named Pipe -> Authenticated IPC Server -> CEF Host Process -> Navigation Processing`

- `NavigationRouter` / `NavigationTicket` remain the only routing system (`NavigationRouter.h`).
- `BhoIpcBridge` sends only after `RebornBHO::HandleBeforeNavigate2` receives `RouteDecision::kCancelAndRouteToCef` and passes `decision.ticket_id`.
- `CefHostIpcBridge::OnMessage` validates ticket/browser/session/URL against the existing router ticket before accepting.

## Components
- `Development/Phase75/src/ipc/NavigationIpcContract.h`: length-prefixed navigation payload codec, reuses existing ticket/browser fields.
- `IpcProtocol.*`: 40-byte little-endian header, strict validation, codec.
- `NamedPipe.*`: local message-mode overlapped pipe transport.
- `IpcIdentity.*`: OS identity (PID/SID/session/image), restrictive SDDL, bootstrap file.
- `IpcCrypto.*`: CNG RNG, DPAPI `CRYPTPROTECT_UI_FORBIDDEN`, BCrypt HMAC-SHA256, secure clear.
- `IpcAuth.*`: nonce replay/session guard.
- `IpcServer.*`: accept/auth/dispatch loop, handler interface.
- `IpcClient.*`: async connect/write/read threads.
- `BhoIpcBridge.*`: router-ticket to IPC bridge, non-blocking send, timeout/disconnect/shutdown handling.
- `CefHostIpcBridge.*`: validates and routes authenticated messages to router state.

## Security boundaries
- Server binds local pipe with user-only SDDL (`O:<sid>G:<sid>D:P(A;;GA;;;<sid>)`) and `PIPE_REJECT_REMOTE_CLIENTS`.
- Client identity is OS-derived from the connected pipe handle; client-claimed identity is not trusted.
- Handshake requires DPAPI-protected session key + HMAC-SHA256 proof over OS-bound transcript.
- Malformed/unauthorized messages are counted/rejected and do not reach navigation handler.

## Not claimed
- No genuine IE BHO registration/activation, no live IE navigation interception, no CEF rendering integration, no sandbox disable.
