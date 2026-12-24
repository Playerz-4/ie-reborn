# Named Pipe Transport Implementation (Phase 7.5.3A)

## Transport
- Local Windows named pipe, message mode, byte/read-write duplex, overlapped I/O (`NamedPipe.cpp`).
- Server creation: `CreateNamedPipeW` with `PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED`, `PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS`, `PIPE_UNLIMITED_INSTANCES`.
- No remote network endpoints/listeners.

## Security / ACL
- Pipe DACL is restrictive user-only SDDL built from current process user SID: `O:<sid>G:<sid>D:P(A;;GA;;;<sid>)`.
- No Everyone / Anonymous / broad Users ACEs are added.
- `IpcIdentity::CreateCustomSecurityAttributes` converts SDDL via `ConvertStringSecurityDescriptorToSecurityDescriptorW`.

## Pipe naming / bootstrap
- Pipe name is per-user/per-session and includes a 32-hex CNG random token:
  `\\.\pipe\ie-reborn-p75-u<rid>-s<session>-<32hex>` (`MakePipeName`).
- Optional bootstrap file (`DefaultBootstrapPath`: `%LOCALAPPDATA%\IE-Reborn\ipc\session.dat`) stores pipe name + DPAPI-protected key + epoch.
- Bootstrap write uses a fresh restrictive DACL (`CreateFileW` with user-only SECURITY_ATTRIBUTES, `CREATE_NEW`) and `FILE_FLAG_WRITE_THROUGH`; pre-existing file is removed before create.

## Connection / I/O behavior
- Client connect retries transient `ERROR_PIPE_BUSY/FILE_NOT_FOUND/PATH_NOT_FOUND/SEM_TIMEOUT` within bounded timeout; `ERROR_ACCESS_DENIED` is not retried.
- Reads/writes use overlapped operations with bounded timeouts and cancellation/drain (`CancelIoEx` + `GetOverlappedResult(..., TRUE)` on cancel path).
- Synchronous overlapped completions are honored (fix for `gle=233` / missing byte count).
- Frame size limit is `kHeaderSize + kMaxPayload + 1`; oversized frames rejected.
- Clean disconnect closes handle; server loop exits on broken pipe/cancel.

## Verification
- `Phase75IpcNamedPipeTests` (CI x86+x64): successful connection, multiple messages, restrictive ACL rejection (`ERROR_ACCESS_DENIED`), connect timeout, duplicate connection handling by server policy tests, read timeout, unexpected disconnect, oversized frame rejection, clean shutdown, bootstrap file create/read/default path.
- CI run: https://github.com/Playerz-4/ie-reborn/actions/runs/51565447881.
