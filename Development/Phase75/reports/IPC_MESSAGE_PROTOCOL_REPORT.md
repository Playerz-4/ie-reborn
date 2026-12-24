# IPC Message Protocol Report (Phase 7.5.3A)

## Header (40 bytes, little-endian)
| Field | Size |
|---|---:|
| magic (`0x52304252`, `RBOR`) | 4 |
| version (`1`) | 2 |
| type | 2 |
| message_id | 8 |
| session_id | 8 |
| ticket_id | 8 |
| browser_instance_id | 4 |
| payload_length | 4 |

## Message types
Client->server: `SessionAuth(2)`, `SessionTerminate(3)`, `NavigationRequest(4)`, `NavigationCompleted(7)`, `NavigationFailed(8)`, `BrowserInstance(9)`.
Server->client: `SessionInit(1)`, `SessionAuth(2 response path reserved by enum)`, `SessionReady(10)`, `SessionTerminate(3)`, `NavigationAccepted(5)`, `NavigationRejected(6)`, `NavigationCompleted(7)`, `NavigationFailed(8)`, `BrowserInstance(9)`.
Direction is enforced (`IsClientToServerType` / `IsServerToClientType`).

## Validation
- Reject bad magic, bad version, unknown type, truncated header/frame, payload length mismatch, oversized payload (`kMaxPayload=65536`).
- Reject missing/zero message_id/session_id where required; reject invalid ticket/browser IDs for navigation messages.
- Strict UTF-8 validation for text payloads (reject overlong, surrogate, >U+10FFFF, truncated).
- `SessionInit` and `SessionAuth` payloads are binary and exempt from UTF-8 text validation.
- URL validation: http/https/file/about:blank only; reject javascript/vbscript/data:text/html and control chars.
- Duplicate message IDs per session rejected (`MarkMessageSeen`).

## Payloads
- `SessionInit`: 32-byte server nonce + 4-byte length + DPAPI blob.
- `SessionAuth`: 32-byte client nonce + 32-byte HMAC-SHA256.
- `NavigationRequest`: URL string payload (validated); ticket/browser IDs carried in header.
- `NavigationAccepted/Rejected/Completed/Failed`: length-prefixed fields (url/status/error) via `EncodeNavigationPayload`/`DecodeNavigationPayload`.
- `ToNavigationContract` copies ticket/browser IDs from header into contract struct.

## Verification
- `Phase75IpcProtocolTests` (88 checks): valid round trip, unknown type, bad version, invalid length, oversized frame, truncated frame, invalid session/ticket IDs, malformed navigation URL, replayed message ID guard helper behavior, nonce/session expiry semantics.
- CI: https://github.com/Playerz-4/ie-reborn/actions/runs/51565447881 (x86+x64 pass).
