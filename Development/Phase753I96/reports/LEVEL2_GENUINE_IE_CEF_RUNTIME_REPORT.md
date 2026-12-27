# Phase 7.5.3I.9.6 Level 2 - Genuine Internet Explorer to Actual CEF Browser Runtime Report

## PREFLIGHT READINESS ONLY - EXPERIMENT NOT AUTHORIZED AND NOT EXECUTED

- **Preflight date:** 2026-12-27
- **Authorization status:** NOT RECEIVED. The current instruction authorizes preflight and preparation only. I.9.5 authorization is explicitly NOT reused.
- **Required separate authorization phrase:** `YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT`
- **What was NOT done:** No genuine `iexplore.exe` launched for an integration test; no Integration Agent instructed to monitor a test navigation; no authenticated IPC test navigation sent; no Level 2 claim made; no registry, policy, Defender, UAC, Protected Mode/EPM, or CEF sandbox modification.
- **Classification:** **PARTIAL** (Level 1 and standalone CEF host CI established; Level 2 NOT established).

## 1. Baseline and repository state

- **Branch:** `phase75-ie-integration`
- **HEAD:** `1c28576f3130149cc7f63b46c78cc0391110618b` (append-only I.9.6 report record)
- **Verified implementation commit:** `d05458f146bca3fa83db31bd9f743d6fef87f0f4`
- **Last verified CI run:** `52090246901` — https://github.com/Playerz-4/ie-reborn/actions/runs/52090246901 — **success on x86 and x64**
- **Working tree before preflight:** clean tracked tree (only local untracked artifacts/build directories); preflight added only `Development/Phase753I96/scripts/Start-Level2LoopbackEndpoint.ps1`, `Development/Phase753I96/config/level2-test-config.json`, and this report.
- **Existing I.9.6 report preserved:** `Development/Phase753I96/reports/CEF_ROUTER_HOST_INTEGRATION_REPORT.md` (sections 1–12 and all historical addenda unchanged).

### Verified capabilities from CI run 52090246901 (x86 and x64)
- Navigation bridge unit tests PASS; `SUBPROCESS_DISPATCH_PROBE_EXIT_CODE=0`; `REAL_CHILD_DISPATCH_EXIT_CODE=0`.
- `RUNTIME_REGRESSION_EXIT_CODE=0`, `RUNTIME_REGRESSION_FAILURES=0`, `SHUTDOWN_CLEAN=1`.
- Authenticated IPC smoke: `RUNTIME_SMOKE_EXIT_CODE=0`, `client_ok=1`, `router_tickets=1`.
- Real CEF 156 utility child-process dispatch verified (`VERIFIED_CHILD_COUNT=1`, `observed_type_arg_subprocess_marker=True`, `RECURSIVE_BROWSER_INIT_COUNT=0`, `FORK_STORM_GUARD_TRIP=0`).
- Clean shutdown (`SHUTDOWN_CEF_SHUTDOWN_DONE ok=1`, `SHUTDOWN_END clean=1`), sandbox ON with `bootstrap.exe`, CEF `156.0.35+Chromium 8078.149` version/SHA256 gate intact.

## 2. Confirmed existing integration architecture (no replacement needed)

Intended and confirmed chain:

```text
Genuine iexplore.exe
  -> IWebBrowser2 / DWebBrowserEvents2::BeforeNavigate2
  -> RebornIeIntegrationAgentI95.exe (IShellWindows COM discovery)
  -> Authenticated Named-Pipe IPC (IpcClient / IpcBootstrap DPAPI / IpcServer)
  -> RebornCefHostRuntime::OnMessage / HandleNavigationRequestOnUiThread
  -> CefHostIpcBridge / NavigationRouter (host-owned ticket)
  -> RebornNavigationBridge -> BrowserNavigationController::Navigate -> CefFrame::LoadURL
  -> CefBrowserClient (CefLoadHandler / CefDisplayHandler) -> CefBrowserInstance
```

| Transition | Existing implementation | Runtime evidence required |
|---|---|---|
| Genuine IE identity | `C:\Program Files\Internet Explorer\iexplore.exe` (valid Microsoft Authenticode signature, PE machine `0x8664`, file version `11.00.26100.9168`); agent `TryAttachBrowser()` reads `QueryFullProcessImageNameW`, `IsWow64Process2`, `get_HWND`, and attaches `IWebBrowser2` + `DIID_DWebBrowserEvents2` via `IShellWindows` (`CLSID_ShellWindows`) | Process PID/path/arch/version/signature; `IE_WINDOW_DISCOVERED isIexplore=true`; `BROWSER_INTERFACE_ACQUIRED`; `EVENT_ADVISE_SUCCESS`; `Shell.Application.Windows()` HWND/FullName |
| `BeforeNavigate2` | `Sink::Invoke()` handles `DISPID_BEFORENAVIGATE2` (250), extracts URL from `rgvarg[5]`, logs `NAVIGATION_EVENT_RECEIVED` / `NAVIGATION_EVENT_NORMALIZED` with `seq`, `hwnd`, `pid`, `arch`, `exe`, `key`; enqueues `BrowserInstanceIdFromHwnd(hwnd)` and `seq` as client correlation ticket | Agent log line with test URL, `seq`, HWND, PID, genuine IE path |
| Integration Agent IPC client | `IpcForwarder::Worker()` reads `%LOCALAPPDATA%\IE-Reborn\ipc_bootstrap_v1.bin` (or `--bootstrap`), connects via `IpcClient::Connect(protected_key, ...)`, logs `IPC_AUTHENTICATION_SUCCESS session_id=...` and `IPC_MESSAGE_SEND ... ticket=<seq> url=...` | `IPC_AUTHENTICATION_SUCCESS`, `IPC_SESSION_READY`, `IPC_MESSAGE_SEND`, `IPC_MESSAGE_ACKNOWLEDGED type=5` |
| Authenticated IPC server | `IpcServer` authenticates via OS process identity + HMAC-SHA256 transcript (`IpcAuth.cpp`), issues server-side `session_id` (`NewSessionId()`); `IpcBootstrap` publishes DPAPI-protected user-scoped bootstrap file (no registry writes); `RebornCefHostRuntime::StartIpc()` writes bootstrap | Host-side session/auth/accept log (to be added — see Blocker B1), agent `session_id` equality, `IpcClient` ack type `kNavigationAccepted` |
| `CefHostIpcBridge` / `NavigationRouter` | `RuntimeConfig::ticket_provenance` defaults to `TicketProvenanceMode::kExternalAgentCorrelation`: client `ticket_id` is correlation only; `HandleNavigationRequestOnUiThread()` validates URL (`IsSupportedUrl`), browser/session ownership, duplicate reservation `(session, browser, client_ticket)`, and creates a host-owned router ticket via `NavigationRouter::HandleBeforeNavigate2` / `NavigateNewTicket`; maps external `HWND`-derived browser ID to a CEF browser (async creation + `PumpUiThreadWork()` drain) | Host-owned router ticket ID ↔ client correlation ticket ↔ session ID ↔ external HWND-derived browser ID ↔ CEF browser ID ↔ URL |
| Actual CEF browser + lifecycle | `RebornNavigationBridge::ExecuteOnCef()` -> `BrowserNavigationController::Navigate()` -> `CefFrame::LoadURL(url)`; `CefBrowserClient` implements `OnLoadingStateChange`, `OnLoadStart`, `OnLoadEnd`, `OnLoadError`, `OnTitleChange` and forwards to `CefBrowserInstance` | **Central Level 2 requirement:** durable real CEF callback lines bearing actual CEF browser ID, frame ID, URL, HTTP status, and router ticket/session correlation (not currently emitted — see Blocker B1) |

I.9.5 precedent (`51973695088`, `Development/Phase753I95/reports/AUTHENTICATED_IPC_INTEGRATION_REPORT.md`) proved genuine `iexplore.exe` (x64 PID 3000, HWND 197042) -> `BeforeNavigate2` (`seq=1`) -> authenticated IPC (`session_id=15042762494159261876`) -> router acceptance ack (`type=5`). That host was `RebornIeIpcHostSmoke.exe` and had **no actual CEF browser**, so it establishes Level 1 only.

## 3. Genuine Internet Explorer identity (read-only preflight)

Local Windows 11 Enterprise 26200 (x64, standard user `SESE\stum2017014310`, interactive session 1):

| Executable | Size | Product / File version | PE machine | Authenticode |
|---|---|---|---|---|
| `C:\Program Files\Internet Explorer\iexplore.exe` | 846280 | Internet Explorer / `11.00.26100.9168 (WinBuild.160101.0800)` | `0x8664` (x64) | Valid, `CN=Microsoft Windows, O=Microsoft Corporation, L=Redmond, S=Washington, C=US` |
| `C:\Program Files (x86)\Internet Explorer\iexplore.exe` | 821176 | Internet Explorer / `11.00.26100.9168 (WinBuild.160101.0800)` | `0x014C` (x86) | Valid, same Microsoft signer |

- Running `iexplore.exe` processes during preflight: none (read-only `Get-Process` check).
- No HKLM/HKCU Internet Explorer policy keys found that disable IE; Edge policies present are unrelated browser-management settings and were not modified.
- Prior CI evidence on `windows-2022`: genuine x64 `iexplore.exe` launched with `about:blank`, process stayed running with real path and no Edge handoff (`51973695088`, `51612429241`). x86 IE launch not confirmed (`Development/Phase753F/reports/GENUINE_IE11_AVAILABILITY_REPORT.md`).
- Edge, Edge IE mode, WebView2, standalone CEF windows, and hand-constructed IPC requests will NOT be substituted.

## 4. Controlled test endpoint and configuration (prepared, not started)

- **Script:** `Development/Phase753I96/scripts/Start-Level2LoopbackEndpoint.ps1` (PowerShell syntax validated, 0 parse errors; **not started**).
  - Loopback-only `HttpListener` prefix `http://127.0.0.1:31337/phase753-level2/`.
  - Serves exactly one deterministic HTML `200 OK` response for `/phase753-level2/<TestId>`; logs timestamp, method, exact URL, status, request count and remote endpoint; returns 404 for any other path.
  - No external network access, credentials, personal information, or registry writes.
- **Configuration:** `Development/Phase753I96/config/level2-test-config.json` (`status=PREFLIGHT_ONLY_AUTHORIZATION_REQUIRED`, `experiment_executed=false`).
- **Proposed single test URL:** `http://127.0.0.1:31337/phase753-level2/l2-preflight-20261227-9f3c7a1e`
- Loopback TCP port 31337 probed bindable during preflight (bind/close only; no HTTP traffic).
- Expected HTTP evidence: one `SERVED ... status=200 url=<exact proposed URL>` line.

## 5. End-to-end correlation plan (single navigation)

1. Start real CEF 156 host `Phase75CHost.exe` (x64, CEF `bootstrap.exe` + `Phase75CHost.dll`, sandbox ON), writing DPAPI bootstrap `%LOCALAPPDATA%\IE-Reborn\ipc_bootstrap_v1.bin`.
2. Start `RebornIeIntegrationAgentI95.exe` (x64) with `--bootstrap <host bootstrap> --log <agent log>`.
3. Launch **one** genuine `C:\Program Files\Internet Explorer\iexplore.exe` `about:blank`, record PID/arch/version/signature/window HWND, wait for `EVENT_ADVISE_SUCCESS`.
4. Drive **one** `Navigate2(<proposed test URL>)` on that `IWebBrowser2` window via COM `Shell.Application.Windows()` (same documented COM mechanism as I.9.5; no injection/hooks).
5. Correlate: genuine IE PID/HWND/URL -> agent `seq` (client correlation ticket) and `session_id` -> host `session_id` and host-owned `router_ticket` -> external browser ID / CEF browser ID -> CEF `OnBeforeBrowse` (if added) / `OnLoadingStateChange` / `OnLoadStart` / `OnLoadEnd` (`httpStatusCode=200`) / `OnTitleChange` / `OnLoadError` -> loopback `SERVED` line.
6. No reuse of browser IDs/tickets across sessions; duplicate and cross-session protections remain enforced; one window and one navigation only (no expansion without separate review).

### Required processes and expected evidence
- `iexplore.exe` (genuine, Microsoft-signed x64): PID, path, version, signature, HWND, `BeforeNavigate2` URL.
- `RebornIeIntegrationAgentI95.exe`: PID, `IE_WINDOW_DISCOVERED isIexplore=true`, `EVENT_ADVISE_SUCCESS`, `NAVIGATION_EVENT_RECEIVED seq=...`, `IPC_AUTHENTICATION_SUCCESS session_id=...`, `IPC_MESSAGE_SEND ticket=...`, `IPC_MESSAGE_ACKNOWLEDGED type=5`.
- `Phase75CHost.exe` (CEF 156, sandbox ON): PID, `OnSessionOpened` auth/session log, `LEVEL2_ROUTER_TICKET` / dispatch log, CEF lifecycle callback lines with actual CEF `browser_id`, `frame_id`, URL, HTTP status, ticket and session correlation, clean `SHUTDOWN_*`.
- Loopback HTTP endpoint: single `SERVED` line for the unique test URL with `status=200`.

## 6. Blockers / gaps identified during preflight

- **B1 (critical, evidence):** The verified implementation does not yet emit durable CEF lifecycle callback evidence. `CefBrowserClient` forwards `OnLoadingStateChange`/`OnLoadStart`/`OnLoadEnd`/`OnLoadError`/`OnTitleChange` into in-memory `CefBrowserInstance` state only (no `browser_id`, `frame_id`, `httpStatusCode`, URL, or router-ticket log), and `CefRequestHandler::OnBeforeBrowse` is not implemented. `IpcServer`/`NavigationRouter` do not print host-owned router ticket or session acceptance lines. Per Level 2 acceptance criteria 9–10, a scoped evidence logger in the Phase75C host/runtime (mapping active host-owned router ticket + session + external browser ID + CEF browser ID to real CEF callback lines) must be added and re-verified under CI before the experiment can produce sufficient proof. This is additive evidence logging only — no security or routing semantics change.
- **B2 (identity tightening):** `RebornIeIntegrationAgentI95::TryAttachBrowser()` currently logs `isIexplore` by substring but attaches to any `IShellWindows` item exposing `IWebBrowser2`. Before Level 2, gate attachment on exact genuine IE executable path plus valid Microsoft Authenticode signature (read-only `WinVerifyTrust` / `Get-AuthenticodeSignature`), so Edge/Edge-IE-mode or a renamed imitation cannot satisfy the genuine-IE criterion.
- **B3 (harness):** No Level 2 gated workflow/runner script yet connects the Integration Agent to the real CEF host. The I.9.5 workflow targets `RebornIeIpcHostSmoke.exe` (no CEF browser). A narrow, explicitly gated (`workflow_dispatch` with authorization input) harness must launch the real CEF host + agent + loopback endpoint and collect/logs/artifacts. Recommended primary environment: `windows-2022` runner (proven genuine IE x64 launch in `51973695088`), x64, single navigation. The local Windows 11 host also has signed genuine IE binaries, but launchability under this standard user is unverified (would require the authorized experiment itself).
- **B4 (authorization):** Fresh explicit authorization phrase has not been supplied; mandatory stop applies.

## 7. Security invariant verification (preflight)

Preserved/confirmed in code: authenticated named-pipe IPC with DPAPI-protected bootstrap; server-issued session IDs; HMAC-SHA256 authentication with OS process identity; client correlation tickets distinct from host-owned router tickets; duplicate `(session, browser, client_ticket)` protection; cross-session and browser ownership checks; CEF UI-thread dispatch; async browser creation; session-close cleanup; CEF 156 version/SHA256 gate; sandbox ON with `bootstrap.exe`; `EarlyExecuteSubprocessIfNeeded()` first in `RunWinMain`. No `--no-sandbox`, registry writes, process/DLL injection, hooks, BHO installation, policy/Defender/UAC/Protected Mode/EPM changes, or `continue-on-error` introduced. `IE-Reborn/Original/` untouched; all changes under `IE-Reborn/Development/`.

## 8. Readiness verdict

- **Environment:** READY in principle (signed genuine IE binaries available locally and previously launched on `windows-2022`; CEF 156 host x86/x64 CI green; loopback endpoint script/config prepared and syntax-validated).
- **Evidence pipeline:** NOT YET READY until Blockers B1–B3 are resolved so actual CEF lifecycle callbacks can be recorded and correlated to the genuine IE navigation.
- **Authorization:** NOT GRANTED. Preflight stops here.

Requesting separate explicit authorization before any runtime action:
`YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT`

---

# Phase 7.5.3 I.9.6 — Level 2 Authorized Experiment Attempt (BLOCKED by CEF download timeout)

## 9. Experiment execution status (2026-12-27)

- **Date/environment (attempted):** 2026-12-27, GitHub Actions windows-2022 x64 runner (phase75-ie-integration workflow_dispatch).
- **Authorization:** YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT (granted by user; no re-request).
- **Branch:** phase75-ie-integration
- **HEAD at final attempt:** c35e708445863b6abc8e465b98a5dd7540201fb4
- **Preflight commit (preserved):** 929a992befe3f693e1724c7894fef88aa01b5d33
- **Prior verified CEF baseline CI:** 52090246901 (success, d05458f146bca3fa83db31bd9f743d6fef87f0f4)

### Code changes applied (B1/B2/B3)

- 9b6d94c9a21945902148215faa77f27e04d48949 — B1/B2/B3: durable CEF callback diagnostics (Phase73E/src/browser/CefBrowserClient.*, CefBrowserDiagnostics.*), host [LEVEL2_EVIDENCE] correlation (Phase75C/src/runtime/Level2Evidence.*, RebornCefHostRuntime.cpp, Phase75CHostMain.cpp), B2 genuine-IE identity gate (Phase753I95/src/RebornIeIntegrationAgentI95.cpp: exact canonical path, native x64, x64 PE, WinVerifyTrust/Microsoft signer, SHA256, HWND-root-PID check; refuse/no-advise on failure), gated Level 2 workflow (Development/Phase753I96/workflows/level2-genuine-ie-to-cef-runtime.yml).
- dd9bada28052e55116879b1d30c585f9dc06b015 — registered .github/workflows/test-phase753i96-level2-genuine-ie-to-cef.yml for dispatch.
- 2e818172169318f5aa87a4cd23fd3023aa380216 — fixed CEF 156 CefFrame::GetIdentifier() string type and missing Win32 header in Level2Evidence.
- 1dc9d5eaf3008e43343745e7378f1251f0d07f2d — fixed host readiness diagnostic to use Runtime::InitialBrowserId().
- 8850673c381cc25a70d58dc7184b4b8ed4c91b24 — hardened CEF download retry.
- 8cb5db88f8882f271bcb6b77c8e3589c5b1a3c63 — fixed harness bootstrap path to %LOCALAPPDATA%\IE-Reborn\ipc_bootstrap_v1.bin (matches host default), tightened evidence ownership checks (session/client ticket/router ticket/external browser ID/manager instance ID/CEF browser ID/URL), fixed loopback single-request counting.
- 294a9474d7cc573339fedd0c8add6dc9218b33ca — resumable curl download attempt.
- 3aae02a6d10f0b6483a4c10013f819897886a624 — linked wintrust for I.9.5 agent Authenticode verification.
- 4761311f3244c46a9cf5e285097e04c01c077e3f, 3c0c413f112809cfce1e20652f24fc0fb76a766f, c35e708445863b6abc8e465b98a5dd7540201fb4 — harness download hardening/timeout bounds (no routing/security semantics changes).

### Build / verification evidence

- **Phase75C CEF host build+tests (x64+x86, CEF 156 SHA256 gate):** 52107907330 — **SUCCESS** (head 1dc9d5eaf3008e43343745e7378f1251f0d07f2d, includes B1/B2/B3 C++). https://github.com/Playerz-4/ie-reborn/actions/runs/52107907330
- **I.9.5 agent compile in gated Level 2 workflow:** not independently green in CI because all authorized Level 2 workflow runs were blocked before/during CEF download (see below). The wintrust link fix (3aae02a) was applied after identifying the omission; no runtime evidence was collected.

### Authorized runtime experiment attempts (all blocked before experiment execution)

| Run | Head | Result | Blocking point | URL |
|---|---|---|---|---|
| 52109847585 | 294a9474d7cc573339fedd0c8add6dc9218b33ca | cancelled (superseded) | canceled during CEF download before agent link fix would have been needed; no experiment executed | https://github.com/Playerz-4/ie-reborn/actions/runs/52109847585 |
| 52110912892 | 3aae02a5c302fd1f09117104c299b423d250518c | cancelled (stuck) | CEF download step hung >2h with no logs available; canceled; no experiment executed | https://github.com/Playerz-4/ie-reborn/actions/runs/52110912892 |
| 52132827467 | 4761311f3244c46a9cf5e285097e04c01c077e3f | failure | CEF download step timed out after 15 minutes; no experiment executed | https://github.com/Playerz-4/ie-reborn/actions/runs/52132827467 |
| 52137831929 | 3c0c413f112809cfce1e20652f24fc0fb76a766f | failure | CEF download step timed out after 30 minutes; no experiment executed | https://github.com/Playerz-4/ie-reborn/actions/runs/52137831929 |
| 52146679027 | c35e708445863b6abc8e465b98a5dd7540201fb4 | failure | CEF download step timed out after 20 minutes; no experiment executed | https://github.com/Playerz-4/ie-reborn/actions/runs/52146679027 |

### Evidence collected

- No genuine IE PID/HWND/navigation, no agent session/ticket, no host router ticket, no CEF browser ID, no CEF callback, and no loopback SERVED evidence were produced because the runtime job never started (build job blocked on CEF binary download).
- Existing preflight artifacts remain valid: Development/Phase753I96/scripts/Start-Level2LoopbackEndpoint.ps1, Development/Phase753I96/config/level2-test-config.json, this report preflight section.

### Safety / invariant confirmation (for code changes made)

- No --no-sandbox, no registry/policy/Defender/UAC/PM/EPM changes, no injection/hooks/BHO, no unauthenticated IPC, no fake callbacks, no continue-on-error added.
- B2 identity gate refuses attach on non-matching path/signature; it does not bypass Windows security.
- B1/B3 logging is diagnostic-only and does not log secrets/tokens/session keys.
- IE-Reborn/Original/ untouched.
- CEF 156.0.35+g119ea2e+chromium-156.0.8078.149 SHA256 gate retained in workflow.

### Verdict

**LEVEL 2 BLOCKED** — B1/B2/B3 code and gated harness were implemented and the Phase75C CEF x64/x86 build+tests passed (52107907330), but the authorized single-navigation runtime experiment could not be executed because the GitHub Actions runner repeatedly timed out downloading the approved CEF 156 x64 binary before the runtime job started. No direct end-to-end IE→CEF navigation evidence exists; Level 2 is not PASS/PARTIAL/NOT PROVEN by runtime evidence.

### Required next step (same authorization already granted)

Re-run 	est-phase753i96-level2-genuine-ie-to-cef.yml on phase75-ie-integration with uthorization=YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT from an environment/runner that can download the approved CEF 156 archive (or use a cached/pre-staged approved CEF artifact). No code changes required for B1/B2/B3 beyond this report.
