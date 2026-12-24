# IPC <-> CEF Host Integration (Phase 7.5.3C)

## Reused (no rewrite)
- Phase 7.5.3A authenticated named-pipe IPC: `IpcServer/IpcClient/IpcAuth/IpcCrypto/IpcProtocol/NamedPipe`.
- Security preserved: user-only SDDL + `PIPE_REJECT_REMOTE_CLIENTS`, PID/SID/session verification, nonce/session auth, HMAC-SHA256 proof, replay/correlation checks, strict message validation.

## Integration
- `RebornCefHostRuntime` hosts `phase75::ipc::IpcServer` with a handler that:
  - registers browser instances (`kBrowserInstance`)
  - validates/authorizes navigation requests (`kNavigationRequest`) through authoritative Phase75 router/ticket path
  - executes approved navigation on real CEF browser via `RebornNavigationBridge`/`BrowserNavigationController`
  - returns `kNavigationAccepted` / `kNavigationRejected`
  - handles `kNavigationCompleted` / `kNavigationFailed` ticket updates

## Test mode
- Smoke test uses a **controlled local test client** (`IpcClient`) against the real CEF host process/runtime. This is **not genuine IE-originated traffic**.
- Genuine IE BHO->CEF IPC remains **BLOCKED** by Phase 7.5.3B activation constraint (no supported admin-free/registry-free IE BHO/DocObject discovery).

## Not claimed
- No claim of genuine IE-to-CEF communication.
- No claim of real webpage rendering inside IE.


## CI evidence
- https://github.com/Playerz-4/ie-reborn/actions/runs/51588587693 SUCCESS (x86+x64, commit 836df3c). Build + navigation bridge unit tests + real CEF host/authenticated IPC smoke (sandbox ON, controlled client) passed.

