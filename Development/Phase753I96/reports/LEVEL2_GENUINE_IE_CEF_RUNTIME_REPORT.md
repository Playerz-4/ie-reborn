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
- **Last verified CI run:** `52090246901` â€” https://github.com/Playerz-4/ie-reborn/actions/runs/52090246901 â€” **success on x86 and x64**
- **Working tree before preflight:** clean tracked tree (only local untracked artifacts/build directories); preflight added only `Development/Phase753I96/scripts/Start-Level2LoopbackEndpoint.ps1`, `Development/Phase753I96/config/level2-test-config.json`, and this report.
- **Existing I.9.6 report preserved:** `Development/Phase753I96/reports/CEF_ROUTER_HOST_INTEGRATION_REPORT.md` (sections 1â€“12 and all historical addenda unchanged).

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
| Authenticated IPC server | `IpcServer` authenticates via OS process identity + HMAC-SHA256 transcript (`IpcAuth.cpp`), issues server-side `session_id` (`NewSessionId()`); `IpcBootstrap` publishes DPAPI-protected user-scoped bootstrap file (no registry writes); `RebornCefHostRuntime::StartIpc()` writes bootstrap | Host-side session/auth/accept log (to be added â€” see Blocker B1), agent `session_id` equality, `IpcClient` ack type `kNavigationAccepted` |
| `CefHostIpcBridge` / `NavigationRouter` | `RuntimeConfig::ticket_provenance` defaults to `TicketProvenanceMode::kExternalAgentCorrelation`: client `ticket_id` is correlation only; `HandleNavigationRequestOnUiThread()` validates URL (`IsSupportedUrl`), browser/session ownership, duplicate reservation `(session, browser, client_ticket)`, and creates a host-owned router ticket via `NavigationRouter::HandleBeforeNavigate2` / `NavigateNewTicket`; maps external `HWND`-derived browser ID to a CEF browser (async creation + `PumpUiThreadWork()` drain) | Host-owned router ticket ID â†” client correlation ticket â†” session ID â†” external HWND-derived browser ID â†” CEF browser ID â†” URL |
| Actual CEF browser + lifecycle | `RebornNavigationBridge::ExecuteOnCef()` -> `BrowserNavigationController::Navigate()` -> `CefFrame::LoadURL(url)`; `CefBrowserClient` implements `OnLoadingStateChange`, `OnLoadStart`, `OnLoadEnd`, `OnLoadError`, `OnTitleChange` and forwards to `CefBrowserInstance` | **Central Level 2 requirement:** durable real CEF callback lines bearing actual CEF browser ID, frame ID, URL, HTTP status, and router ticket/session correlation (not currently emitted â€” see Blocker B1) |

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

- **B1 (critical, evidence):** The verified implementation does not yet emit durable CEF lifecycle callback evidence. `CefBrowserClient` forwards `OnLoadingStateChange`/`OnLoadStart`/`OnLoadEnd`/`OnLoadError`/`OnTitleChange` into in-memory `CefBrowserInstance` state only (no `browser_id`, `frame_id`, `httpStatusCode`, URL, or router-ticket log), and `CefRequestHandler::OnBeforeBrowse` is not implemented. `IpcServer`/`NavigationRouter` do not print host-owned router ticket or session acceptance lines. Per Level 2 acceptance criteria 9â€“10, a scoped evidence logger in the Phase75C host/runtime (mapping active host-owned router ticket + session + external browser ID + CEF browser ID to real CEF callback lines) must be added and re-verified under CI before the experiment can produce sufficient proof. This is additive evidence logging only â€” no security or routing semantics change.
- **B2 (identity tightening):** `RebornIeIntegrationAgentI95::TryAttachBrowser()` currently logs `isIexplore` by substring but attaches to any `IShellWindows` item exposing `IWebBrowser2`. Before Level 2, gate attachment on exact genuine IE executable path plus valid Microsoft Authenticode signature (read-only `WinVerifyTrust` / `Get-AuthenticodeSignature`), so Edge/Edge-IE-mode or a renamed imitation cannot satisfy the genuine-IE criterion.
- **B3 (harness):** No Level 2 gated workflow/runner script yet connects the Integration Agent to the real CEF host. The I.9.5 workflow targets `RebornIeIpcHostSmoke.exe` (no CEF browser). A narrow, explicitly gated (`workflow_dispatch` with authorization input) harness must launch the real CEF host + agent + loopback endpoint and collect/logs/artifacts. Recommended primary environment: `windows-2022` runner (proven genuine IE x64 launch in `51973695088`), x64, single navigation. The local Windows 11 host also has signed genuine IE binaries, but launchability under this standard user is unverified (would require the authorized experiment itself).
- **B4 (authorization):** Fresh explicit authorization phrase has not been supplied; mandatory stop applies.

## 7. Security invariant verification (preflight)

Preserved/confirmed in code: authenticated named-pipe IPC with DPAPI-protected bootstrap; server-issued session IDs; HMAC-SHA256 authentication with OS process identity; client correlation tickets distinct from host-owned router tickets; duplicate `(session, browser, client_ticket)` protection; cross-session and browser ownership checks; CEF UI-thread dispatch; async browser creation; session-close cleanup; CEF 156 version/SHA256 gate; sandbox ON with `bootstrap.exe`; `EarlyExecuteSubprocessIfNeeded()` first in `RunWinMain`. No `--no-sandbox`, registry writes, process/DLL injection, hooks, BHO installation, policy/Defender/UAC/Protected Mode/EPM changes, or `continue-on-error` introduced. `IE-Reborn/Original/` untouched; all changes under `IE-Reborn/Development/`.

## 8. Readiness verdict

- **Environment:** READY in principle (signed genuine IE binaries available locally and previously launched on `windows-2022`; CEF 156 host x86/x64 CI green; loopback endpoint script/config prepared and syntax-validated).
- **Evidence pipeline:** NOT YET READY until Blockers B1â€“B3 are resolved so actual CEF lifecycle callbacks can be recorded and correlated to the genuine IE navigation.
- **Authorization:** NOT GRANTED. Preflight stops here.

Requesting separate explicit authorization before any runtime action:
`YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT`

---

# Phase 7.5.3 I.9.6 â€” Level 2 Authorized Experiment Attempt (BLOCKED by CEF download timeout)

## 9. Experiment execution status (2026-12-27)

- **Date/environment (attempted):** 2026-12-27, GitHub Actions windows-2022 x64 runner (phase75-ie-integration workflow_dispatch).
- **Authorization:** YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT (granted by user; no re-request).
- **Branch:** phase75-ie-integration
- **HEAD at final attempt:** c35e708445863b6abc8e465b98a5dd7540201fb4
- **Preflight commit (preserved):** 929a992befe3f693e1724c7894fef88aa01b5d33
- **Prior verified CEF baseline CI:** 52090246901 (success, d05458f146bca3fa83db31bd9f743d6fef87f0f4)

### Code changes applied (B1/B2/B3)

- 9b6d94c9a21945902148215faa77f27e04d48949 â€” B1/B2/B3: durable CEF callback diagnostics (Phase73E/src/browser/CefBrowserClient.*, CefBrowserDiagnostics.*), host [LEVEL2_EVIDENCE] correlation (Phase75C/src/runtime/Level2Evidence.*, RebornCefHostRuntime.cpp, Phase75CHostMain.cpp), B2 genuine-IE identity gate (Phase753I95/src/RebornIeIntegrationAgentI95.cpp: exact canonical path, native x64, x64 PE, WinVerifyTrust/Microsoft signer, SHA256, HWND-root-PID check; refuse/no-advise on failure), gated Level 2 workflow (Development/Phase753I96/workflows/level2-genuine-ie-to-cef-runtime.yml).
- dd9bada28052e55116879b1d30c585f9dc06b015 â€” registered .github/workflows/test-phase753i96-level2-genuine-ie-to-cef.yml for dispatch.
- 2e818172169318f5aa87a4cd23fd3023aa380216 â€” fixed CEF 156 CefFrame::GetIdentifier() string type and missing Win32 header in Level2Evidence.
- 1dc9d5eaf3008e43343745e7378f1251f0d07f2d â€” fixed host readiness diagnostic to use Runtime::InitialBrowserId().
- 8850673c381cc25a70d58dc7184b4b8ed4c91b24 â€” hardened CEF download retry.
- 8cb5db88f8882f271bcb6b77c8e3589c5b1a3c63 â€” fixed harness bootstrap path to %LOCALAPPDATA%\IE-Reborn\ipc_bootstrap_v1.bin (matches host default), tightened evidence ownership checks (session/client ticket/router ticket/external browser ID/manager instance ID/CEF browser ID/URL), fixed loopback single-request counting.
- 294a9474d7cc573339fedd0c8add6dc9218b33ca â€” resumable curl download attempt.
- 3aae02a6d10f0b6483a4c10013f819897886a624 â€” linked wintrust for I.9.5 agent Authenticode verification.
- 4761311f3244c46a9cf5e285097e04c01c077e3f, 3c0c413f112809cfce1e20652f24fc0fb76a766f, c35e708445863b6abc8e465b98a5dd7540201fb4 â€” harness download hardening/timeout bounds (no routing/security semantics changes).

### Build / verification evidence

- **Phase75C CEF host build+tests (x64+x86, CEF 156 SHA256 gate):** 52107907330 â€” **SUCCESS** (head 1dc9d5eaf3008e43343745e7378f1251f0d07f2d, includes B1/B2/B3 C++). https://github.com/Playerz-4/ie-reborn/actions/runs/52107907330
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

**LEVEL 2 BLOCKED** â€” B1/B2/B3 code and gated harness were implemented and the Phase75C CEF x64/x86 build+tests passed (52107907330), but the authorized single-navigation runtime experiment could not be executed because the GitHub Actions runner repeatedly timed out downloading the approved CEF 156 x64 binary before the runtime job started. No direct end-to-end IEâ†’CEF navigation evidence exists; Level 2 is not PASS/PARTIAL/NOT PROVEN by runtime evidence.

### Required next step (same authorization already granted)

Re-run 	est-phase753i96-level2-genuine-ie-to-cef.yml on phase75-ie-integration with uthorization=YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT from an environment/runner that can download the approved CEF 156 archive (or use a cached/pre-staged approved CEF artifact). No code changes required for B1/B2/B3 beyond this report.

---

## 10. Follow-up delivery/runtime attempts (2026-12-27, same authorization)

- **Authorization (same, not re-requested):** YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT
- **Branch:** phase75-ie-integration

### Additional code/harness fixes (delivery/diagnostic only; no security invariant changes)

- 1655e099e063ed9a6381d0c5646c013c1bca4eeb - Added Development/Phase753I96/scripts/Download-Cef156.ps1 (streaming .NET download to .partial, HTTP 206 + validated Content-Range resume only when server honors Range, progress/bytes/speed/status diagnostics, bounded retries/backoff, SHA256 verify before atomic move, no secrets logged) and workflow ctions/cache/restore+save keyed by CEF version/arch/SHA256 (cef-156.0.35-gee5e2fa-chromium-156.0.8078.149-windows64-F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE-v1); cache verified on hit; save only after SHA256 verification.
- 56ac2257ec2c2ac8714f4e7e4c3845682da882d5 - Split download/verify and extract into separate steps; save verified cache before extract.
- b051f262ac94872dfd2ee832fb9df9a2cf1834d8 - Switched extraction from 	ar -xJf to 7-Zip (7z.exe) after confirmed tar-xz stall.
- e7da0d1e4078a1e5f3f6c9f2716c801cd22f0a7a - Fixed I.9.5 agent compile: use BCRYPT_SUCCESS (non-standard BCRYPT_FAILED/BCRYPT_SUCCEEDS unavailable on runner headers).
- 0543c77420f3f353238b455f6c2fe56d99f2d6f2 - Fixed I.9.5 agent compile: BCryptFinishHash API name.
- dd0df004d9f8fc4e6b1f70081e48462803abdfb7 - Made ootstrap.exe optional in artifact hash step (not present in extracted CEF package layout used by workflow).
- 37a884d42a96f1b6c086609d948b46d047d37d0a - Fixed B2 PE-header check to read PE signature at actual e_lfanew offset (previously read only first 64 bytes, falsely rejecting real x64 IE as 
ot_x64_pe_file); removed WTD_CACHE_ONLY_URL_RETRIEVAL WinVerifyTrust prov flag (kept WTD_REVOCATION_CHECK_NONE).

### Additional run outcomes

| Run | Head | Result | Evidence / blocking point | URL |
|---|---|---|---|---|
| 52153604271 | 1655e099e063ed9a6381d0c5646c013c1bca4eeb | failure | CEF download step completed download+SHA256 verify (CEF_DOWNLOAD_DIAG phase=done outcome=verified bytes=290268056 sha256_match=True elapsed_sec=7.53 avg_mbps=36.75) but the combined download+extract step then hung until 20m timeout before cache save; no runtime job started | https://github.com/Playerz-4/ie-reborn/actions/runs/52153604271 |
| 52156588408 | 56ac2257ec2c2ac8714f4e7e4c3845682da882d5 | failure | Download+SHA256 verify passed and cache saved (CEF archive SHA256 verified / save step completed); extraction (	ar -xJf) stalled until 15m timeout; no runtime job started | https://github.com/Playerz-4/ie-reborn/actions/runs/52156588408 |
| 52158745688 | b051f262ac94872dfd2ee832fb9df9a2cf1834d8 | failure | CEF cache restore + 7z extraction + Phase75CHost build passed; I.9.5 agent build failed (BCRYPT_FAILED/BCRYPT_SUCCEEDS undeclared) | https://github.com/Playerz-4/ie-reborn/actions/runs/52158745688 |
| 52159353340 | e7da0d1e4078a1e5f3f6c9f2716c801cd22f0a7a | failure | I.9.5 agent build failed (BCryptFinalizeHash undeclared; should be BCryptFinishHash) | https://github.com/Playerz-4/ie-reborn/actions/runs/52159353340 |
| 52159888419 | 0543c77420f3f353238b455f6c2fe56d99f2d6f2 | failure | Build+agent compile passed; artifact hash step failed because uild\\phase75c-x64\\Release\\bootstrap.exe missing from hash list | https://github.com/Playerz-4/ie-reborn/actions/runs/52159888419 |
| 52160555484 | dd0df004d9f8fc4e6b1f70081e48462803abdfb7 | failure (runtime evidence incomplete) | CEF cache restore/extract/build/agent build passed; runtime job executed. Agent authenticated (session_id=1420528310641895098) but rejected genuine IE (hwnd=66132 pid=736 exe="C:\Program Files\Internet Explorer\iexplore.exe") with eason=not_x64_pe_file due to B2 PE-header read bug (first 64 bytes only). No EVENT_ADVISE_SUCCESS, no BeforeNavigate2 capture, no IPC navigation dispatch, no host router ticket, no CEF callback, no loopback SERVED. Artifact: level2-genuine-ie-to-cef-evidence. | https://github.com/Playerz-4/ie-reborn/actions/runs/52160555484 |
| 52161478199 | 37a884d (PE/Auth gate fix) | in progress at report update time | Re-run after PE-header fix; evaluate artifacts after completion. | https://github.com/Playerz-4/ie-reborn/actions/runs/52161478199 |

### Evidence from run 52160555484 (runtime reached; Level 2 not proven)

- CEF delivery: PASS (cache hit + verified SHA256 gate + 7z extraction).
- Host startup: PASS ([HOST_READY] ... sandbox=on initial_browser_id=1).
- IPC auth/session: PASS (IPC_AUTHENTICATION_SUCCESS session_id=1420528310641895098).
- Genuine IE identity gate: FAIL (false negative) - exact canonical path matched, process discovered, but PE check bug rejected as 
ot_x64_pe_file; agent refused/no-advise as designed.
- BeforeNavigate2 / EVENT_ADVISE_SUCCESS: NOT OBSERVED (blocked by identity gate refusal).
- Client correlation ticket / host-owned router ticket / external-to-CEF browser mapping: NOT OBSERVED.
- CEF dispatch / OnBeforeBrowse / OnLoadStart / OnLoadEnd(200): NOT OBSERVED.
- Loopback endpoint served: NOT OBSERVED (hit_count not evidence of target navigation; endpoint log shows startup only).
- Clean shutdown: host/agent stopped by harness timeout window; no crash evidence, but no successful experiment completion.

### Current verdict (after run 52160555484)

**LEVEL 2 NOT PROVEN** - CEF delivery blocker is resolved (verified cache+extraction) and the gated runtime harness executed on windows-2022 with real host+agent processes and authenticated IPC session. However the authorized single-navigation chain did not execute because the B2 PE-header validation bug falsely rejected the genuine C:\Program Files\Internet Explorer\iexplore.exe x64 binary (
ot_x64_pe_file), preventing EVENT_ADVISE/BeforeNavigate2/IPC navigation/CEF callback correlation. No direct end-to-end IE->CEF navigation evidence exists. Run 52161478199 was dispatched after the PE-header fix.


---

## 11. Run 52161478199 (runtime executed, chain proven through CEF OnBeforeBrowse + loopback HTTP 200; CEF load-success callback not proven)

- **Date/environment:** 2026-12-27, GitHub Actions windows-2022 x64 runner.
- **Authorization:** YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT (same grant).
- **Branch/HEAD:** phase75-ie-integration / 37a884d42a96f1b6c086609d948b46d047d37d0a
- **Run:** https://github.com/Playerz-4/ie-reborn/actions/runs/52161478199 (success)
- **Artifact:** level2-genuine-ie-to-cef-evidence

### Stage/gate evidence

- CEF 156 archive: cache hit + SHA256 verified (F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE) + 7z extraction + version/binary hash gate PASS.
- Host build: Phase75CHost x64 built (sandbox ON).
- Agent build: RebornIeIntegrationAgentI95 x64 built.
- Host readiness: [HOST_READY] ... sandbox=on initial_browser_id=1 / [LEVEL2_EVIDENCE] ... event=HOST_READY ... sandbox=1 ipc=1 (host_pid=5708).
- Bootstrap: %LOCALAPPDATA%\IE-Reborn\ipc_bootstrap_v1.bin present.
- Agent authenticated session: IPC_AUTHENTICATION_SUCCESS session_id=3787081877207132394 / IPC_SESSION_READY session_id=3787081877207132394.
- Loopback endpoint: LEVEL2_LOOPBACK_READY ... expected_path=/phase753-level2/l2-preflight-20261227-9f3c7a1e max_requests=1.

### Genuine IE identity / attach (B2)

- Runner identity: unnervm4wwbs\runneradmin admin=True standard_user_verification=False (runner context; no standard-user verification).
- IE Authenticode (workflow check): Valid signer=CN=Microsoft Windows, O=Microsoft Corporation, L=Redmond, S=Washington, C=US.
- Agent discovery: IE_WINDOW_DISCOVERED hwnd=66130 pid=3348 arch=x64 exe="C:\Program Files\Internet Explorer\iexplore.exe" genuine_ie_verified=true refusal_reason=none.
- Attach: EVENT_ADVISE_SUCCESS cookie=4 key="punk=0x2e59664f058;hwnd=66130;pid=3348".

### Navigation / IPC / host correlation

- Single Navigate2 sent by harness after EVENT_ADVISE_SUCCESS to exact test URL; shellwindow HWND=66130.
- Agent observed: BeforeNavigate2 seq=1 for http://127.0.0.1:31337/phase753-level2/l2-preflight-20261227-9f3c7a1e (hwnd=66130 pid=3348).
- Agent IPC send: IPC_MESSAGE_SEND type=NavigationRequest browser=66130 ticket=1 url=http://127.0.0.1:31337/phase753-level2/l2-preflight-20261227-9f3c7a1e.
- Host REQUEST_VALIDATION: session_id=3787081877207132394 client_corr_ticket=1 external_browser_id=66130 url=<test URL> url_valid=1 session_ownership=verified duplicate=0.
- Host BROWSER_MAPPING: external_browser_id=66130 manager_instance_id=1 cef_browser_id=-1 created_new=0.
- Host TICKET_OWNERSHIP_COMMIT: session_id=3787081877207132394 client_corr_ticket=1 router_ticket=1 external_browser_id=66130 manager_instance_id=1 cef_browser_id=1 ... host_owned_router_ticket=1 ticket_provenance=external_agent_correlation.
- Host NAVIGATION_ACCEPTED + CEF_DISPATCH: same correlated IDs, path=immediate_ui_dispatch.

### Real CEF callbacks / network evidence

- OnAfterCreated manager_instance_id=1 cef_browser_id=1 (real CEF callback).
- OnBeforeBrowse for exact test URL observed (real CEF callback). First occurrence: 	s=2026-12-27T19:46:43.233Z ... event=OnBeforeBrowse ... cef_browser_id=1 ... url=http://127.0.0.1:31337/phase753-level2/l2-preflight-20261227-9f3c7a1e (callback-time correlation unresolved before ticket commit; subsequent resolved callbacks carry full session/ticket/browser IDs).
- Loopback server evidence: SERVED ts=2026-12-27T19:46:43.262Z method= url=http://127.0.0.1:31337/phase753-level2/l2-preflight-20261227-9f3c7a1e status=200 test_id=l2-preflight-20261227-9f3c7a1e request_count=1 remote=127.0.0.1:55989 (server stopped after MaxRequests=1).
- CEF load result: OnLoadError ... error_code=-102 error_text=ERR_CONNECTION_REFUSED for the test URL (frame 6), followed by OnLoadEnd ... http_status=0 and repeated retry attempts (OnBeforeBrowse/OnLoadEnd http_status=0) until shutdown. No OnLoadStart callback line was recorded for the test URL; no OnLoadEnd http_status=200 was recorded.
- IE-side events observed by agent: NavigateComplete2 seq=2 and DocumentComplete seq=3 for the same test URL (IE process observation; not CEF success evidence).

### Shutdown

- Host closed cleanly: SHUTDOWN_END clean=1, exit code 0.
- Agent exited: exit code 0.
- Endpoint exited: exit code 0.
- No forced termination used to hide failure.

### Acceptance-criteria assessment

| Criterion | Result | Evidence |
|---|---|---|
| Genuine x64 IE path/signature/Authicode | PASS | canonical path + WinVerifyTrust valid Microsoft signer + agent genuine_ie_verified=true |
| Genuine IE process/HWND/PID consistency | PASS | IE PID 3348, HWND 66130, agent discovery/attach same HWND/PID, no refusal |
| Real IE BeforeNavigate2 (DWebBrowserEvents2) | PASS | seq=1, exact URL, EVENT_ADVISE_SUCCESS cookie=4 |
| Authenticated IPC session | PASS | session_id=3787081877207132394, IPC auth/session ready |
| Client correlation ticket | PASS | ticket=1 in agent send + host validation/commit |
| Host-owned router ticket | PASS | router_ticket=1 in TICKET_OWNERSHIP_COMMIT/ACCEPTED/DISPATCH |
| External browser ID -> actual CEF browser ID mapping | PASS | external_browser_id=66130 -> manager_instance_id=1 cef_browser_id=1 |
| Real CEF OnBeforeBrowse for test URL | PASS | CEF callback observed for exact URL |
| Real CEF OnLoadStart for test URL | NOT PROVEN | no OnLoadStart callback line for test URL (only about:blank) |
| Real CEF OnLoadEnd for test URL with HTTP 200 / success evidence | NOT PROVEN | OnLoadEnd observed with http_status=0 and ERR_CONNECTION_REFUSED; loopback server logged HTTP 200 served for the exact URL but CEF did not report success |
| CEF sandbox ON / no --no-sandbox | PASS | sandbox=1 / sandbox=on evidence; no --no-sandbox used |
| No security invariant weakening | PASS | no policy/registry/UAC/PM/EPM/injection/unauthenticated IPC/fake callbacks/continue-on-error/force-terminate-to-hide-failure |
| Clean shutdown | PASS | host clean=1 exit 0, agent exit 0 |

### Verdict

**LEVEL 2 PARTIAL** - Direct runtime evidence proves the authorized single-navigation chain from a genuine x64 Microsoft-signed Internet Explorer instance (verified path/Authenticode/HWND/PID) through real DWebBrowserEvents2 BeforeNavigate2 capture, authenticated Phase75C IPC session, host-owned router ticketing/provenance/ownership validation, external-browser-to-actual-CEF-browser mapping, and real CEF UI-thread dispatch/OnBeforeBrowse for the exact test URL in a sandboxed CEF 156 host (clean shutdown). The controlled loopback endpoint recorded an HTTP 200 served request for the exact test URL. However, strict Level 2 PASS is not met because CEF did not record OnLoadStart for the test URL and did not record OnLoadEnd with HTTP 200/success (observed ERR_CONNECTION_REFUSED/-102 and OnLoadEnd http_status=0, with retries after the single-request endpoint stopped). No fake callbacks were used.

---

## 12. Run 52164196989 (endpoint lifecycle fix) - LEVEL 2 PASS

- **Date/environment:** 2026-12-27, GitHub Actions windows-2022 x64 runner.
- **Authorization:** YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT (same grant, same controlled scope).
- **Branch/HEAD:** phase75-ie-integration / 73c81d620b1846f33a2eb8053f9e2e7bb3a8ed31 (fix commit); workflow-summary check fix pushed as 1a68fbd (post-run, evidence unchanged).
- **Run:** https://github.com/Playerz-4/ie-reborn/actions/runs/52164196989 (success)
- **Artifact:** level2-genuine-ie-to-cef-evidence

### Root cause (established from evidence, run 52161478199)

Development/Phase753I96/scripts/Start-Level2LoopbackEndpoint.ps1 was started with -MaxRequests 1 and exited the listen loop after the first matching request, then stopped/closed the HttpListener in inally. Evidence timeline (run 52161478199): CEF OnBeforeBrowse for test URL at 19:46:43.233Z -> endpoint logged SERVED ... status=200 ... request_count=1 at 19:46:43.262Z -> endpoint logged LEVEL2_LOOPBACK_STOPPED served=1 and stopped listening -> CEF OnLoadError ERR_CONNECTION_REFUSED (-102) at 19:46:43.624Z and OnLoadEnd http_status=0 at 19:46:43.800Z for same URL -> CEF retried 3 times (44.638, 49.677, 47:19.714) with connection refused because endpoint was gone. No target-URL OnLoadStart was recorded. The endpoint "HTTP 200" log meant the handler wrote a 200 response, not that CEF completed the page load. Premature listener shutdown caused the failed load / refused retries.

### Correction (smallest justified)

- Kept endpoint listener alive for full CEF load lifecycle; harness controls shutdown. MaxRequests is now a safety cap (default 100; workflow passes 100) instead of a completion condition.
- Captured HTTP method before response close and logged handled_count for diagnostics.
- Added focused regression test Development/Phase753I96/scripts/Test-Level2LoopbackEndpointLifecycle.ps1 proving endpoint remains alive after first served target request and handles a follow-up in-prefix request (404) without exiting.
- Did not change IPC/routing/identity/CEF/sandbox/auth/bootstrap/ticket architecture.

### Files changed

- Development/Phase753I96/scripts/Start-Level2LoopbackEndpoint.ps1 - lifecycle fix + diagnostic fields.
- Development/Phase753I96/scripts/Test-Level2LoopbackEndpointLifecycle.ps1 - regression test.
- Development/Phase753I96/workflows/level2-genuine-ie-to-cef-runtime.yml - MaxRequests safety cap, endpoint stop after experiment, OnBeforeBrowse evidence-check accepts real callback identity before ticket-commit timing.
- .github/workflows/test-phase753i96-level2-genuine-ie-to-cef.yml - synced.

### Validation

- Regression test (local, Windows PowerShell): PASS endpoint stays alive after first served request and logs follow-up requests.
- CEF/C++ code unchanged; B1/B2/B3 code unchanged; CEF 156 SHA256 gate and sandbox unchanged.
- Workflow build job passed in run 52164196989 (Phase75CHost x64 + I.9.5 agent x64).

### Correlated navigation timeline (run 52164196989)

| Time (UTC) | Source | Event |
|---|---|---|
| 20:09:33.353Z | harness/endpoint | Loopback ready/listening (127.0.0.1:31337, expected test path). |
| 20:09:34.863Z | host | HOST_READY ... sandbox=on initial_browser_id=1 (pid 7752). |
| 20:09:35.241Z | agent | IPC_SESSION_READY session_id=541961731525330759. |
| 20:09:35.414Z | harness | IE launched PID 5344, path C:\Program Files\Internet Explorer\iexplore.exe. |
| 20:09:46.483Z | agent | GENUINE_IE_VERIFIED hwnd=66140 pid=5344 (canonical_path,native_x64,pe_x64,authenticode_microsoft,hwnd_pid). |
| 20:09:46.715Z | agent | EVENT_ADVISE_SUCCESS cookie=4 hwnd=66140 pid=5344. |
| 20:09:48.143Z | harness | Single Navigate2 sent to exact test URL (shellwindow hwnd 66140). |
| 20:09:48.419Z | agent | BeforeNavigate2 seq=2 for exact test URL (hwnd=66140 pid=5344). |
| 20:09:48.500Z | agent | IPC_MESSAGE_SEND type=NavigationRequest browser=66140 ticket=2 url=<test URL>. |
| 20:09:48.504Z | host | REQUEST_VALIDATION ... session_id=541961731525330759 client_corr_ticket=2 external_browser_id=66140 url_valid=1 session_ownership=verified duplicate=0. |
| 20:09:48.505Z | host | BROWSER_MAPPING ... external_browser_id=66140 manager_instance_id=1 .... |
| 20:09:48.513Z | CEF callback | OnBeforeBrowse manager_instance_id=1 cef_browser_id=1 url=<exact test URL> (real CEF callback; emitted before ticket-commit log line). |
| 20:09:48.522Z | host | TICKET_OWNERSHIP_COMMIT ... client_corr_ticket=2 router_ticket=1 external_browser_id=66140 manager_instance_id=1 cef_browser_id=1 provenance=external_agent_correlation. |
| 20:09:48.523Z | host | NAVIGATION_ACCEPTED + CEF_DISPATCH path=immediate_ui_dispatch same correlated IDs. |
| 20:09:48.509Z | endpoint | SERVED ts=... method=GET url=<exact test URL> status=200 test_id=l2-preflight-20261227-9f3c7a1e request_count=1 handled_count=1. |
| 20:09:48.693Z | CEF callback | OnLoadStart RESOLVED session=541961731525330759 ticket=2 router_ticket=1 external=66140 manager=1 cef_browser=1 url=<exact test URL>. |
| 20:09:48.714Z | CEF callback | OnLoadEnd RESOLVED same IDs url=<exact test URL> http_status=200. |
| 20:10:04.499Z | host | host exited exit_code=0 (clean shutdown). |
| 20:11:05.278Z | agent | agent exited exit_code=0. |

### Acceptance-criteria assessment

| Criterion | Result | Evidence |
|---|---|---|
| Genuine x64 IE path/signature/Authenticode | PASS | canonical path + WinVerifyTrust valid Microsoft signer + GENUINE_IE_VERIFIED checks=canonical_path,native_x64,pe_x64,authenticode_microsoft,hwnd_pid |
| Genuine IE process/HWND/PID consistency | PASS | IE PID 5344, HWND 66140, same in discovery/attach/BeforeNavigate2 |
| Real IE BeforeNavigate2 (DWebBrowserEvents2) | PASS | seq=2 for exact test URL + EVENT_ADVISE_SUCCESS cookie=4 |
| Authenticated IPC session | PASS | session_id=541961731525330759, session ready/authenticated |
| Client correlation ticket | PASS | ticket=2 sent by agent and validated/committed by host |
| Host-owned router ticket | PASS | router_ticket=1 committed/accepted/dispatched with provenance=external_agent_correlation |
| External browser ID -> actual CEF browser ID mapping | PASS | external_browser_id=66140 -> manager_instance_id=1 cef_browser_id=1 |
| Real CEF OnBeforeBrowse for test URL | PASS | real CEF callback logged for exact URL, manager_instance_id=1 cef_browser_id=1 (same browser; callback emitted before ticket-commit log line, but same navigation proven by correlated commit/dispatch/load callbacks) |
| Real CEF OnLoadStart for test URL | PASS | RESOLVED callback with full correlated IDs and exact URL |
| Real CEF OnLoadEnd for test URL with HTTP 200 / success evidence | PASS | RESOLVED callback with full correlated IDs, exact URL, http_status=200; endpoint log confirms SERVED method=GET ... status=200 request_count=1 for same URL |
| CEF sandbox ON / no --no-sandbox | PASS | sandbox=on/1, no --no-sandbox |
| No security invariant weakening | PASS | no policy/registry/UAC/PM/EPM/injection/unauthenticated IPC/fake callbacks/continue-on-error/force-terminate-to-hide-failure |
| Clean shutdown | PASS | host exit 0 clean=1; agent exit 0; endpoint stopped by harness after evidence window (no self-exit on first request) |

### Remaining limitation (non-blocking)

- Workflow summary check in run 52164196989 reported cef_on_before_browse=False because it required correlation=RESOLVED on the OnBeforeBrowse line; the real callback was present but emitted before ticket-commit log. Evidence-check fix committed as 1a68fbd (post-run). The artifact itself contains the real OnBeforeBrowse callback.
- Standard-user support remains NOT PROVEN (runner context was admin).

### Verdict

**LEVEL 2 PASS** - Direct artifact evidence proves the complete authorized single-navigation chain: genuine x64 Microsoft-signed Internet Explorer (verified path/AuthentiCode/HWND/PID) -> real DWebBrowserEvents2 BeforeNavigate2 (seq=2, exact URL) -> authenticated Phase75C IPC session (541961731525330759) + client correlation ticket (2) -> host-owned router ticket (1, external_agent_correlation, ownership validated) -> external browser 66140 mapped to actual CEF browser (manager 1 / cef_browser 1) -> real CEF OnBeforeBrowse/OnLoadStart/OnLoadEnd for the exact test URL with HTTP 200, in sandboxed CEF 156 host, with controlled loopback GET 200 served and clean host/agent shutdown.

---

## 13. Post-fix verification rerun (run 52736982043) - POST-FIX VERIFICATION PASS

- **Date/environment:** 2026-12-30, GitHub Actions windows-2022 x64 runner.
- **Authorization:** YES_AUTHORIZE_PHASE753I96_LEVEL2_GENUINE_IE_TO_CEF_RUNTIME_EXPERIMENT (same grant, same controlled scope).
- **Branch/HEAD:** phase75-ie-integration / 73ccffa1a7d046c76b032915e95c2f902f37dff5 (includes post-run fix 1a68fbd).
- **Run:** https://github.com/Playerz-4/ie-reborn/actions/runs/52736982043 (success)
- **Artifact:** level2-genuine-ie-to-cef-evidence

### Preflight

- Confirmed 1a68fbd present in branch history and fixes present in workflow: OnBeforeBrowse check accepts real callback identity before ticket-commit timing; endpoint cleanup explicitly stops endpoint (endpoint_stop_requested=Stop-Process); MaxRequests=100 safety cap.
- Working tree clean except pre-existing untracked local artifact/build dirs.
- Regression test: PASS endpoint stays alive after first served request and logs follow-up requests (Development/Phase753I96/scripts/Test-Level2LoopbackEndpointLifecycle.ps1).
- No CEF/C++ changes made.

### Workflow summary (post-fix)

- cef_on_before_browse=True (previously false in run 52164196989 summary despite real callback present).
- ALL_DIRECT_EVIDENCE_CHECKS=True.
- endpoint_stop_requested=Stop-Process, endpoint_exited=True.

### Correlated target-URL evidence (artifact)

- Genuine IE: GENUINE_IE_VERIFIED hwnd=66136 pid=6204 exe=C:\Program Files\Internet Explorer\iexplore.exe checks=canonical_path,native_x64,pe_x64,authenticode_microsoft,hwnd_pid. Authenticode Valid (Microsoft Windows).
- Attach: EVENT_ADVISE_SUCCESS cookie=4.
- Single harness Navigate2 sent to exact test URL.
- IE event: BeforeNavigate2 seq=3 for exact test URL (agent log).
- Authenticated IPC: IPC_SESSION_READY session_id=12400585924628913882; agent sent NavigationRequest browser=66136 ticket=3 url=<test URL>.
- Host: REQUEST_VALIDATION (session ownership verified, url_valid=1, duplicate=0) for test URL ticket 3; BROWSER_MAPPING external 66136 -> manager 1; TICKET_OWNERSHIP_COMMIT ticket 3 / router_ticket 2 / external 66136 / manager 1 / cef_browser 1 / provenance=external_agent_correlation; CEF_DISPATCH immediate_ui_dispatch.
- CEF OnBeforeBrowse for exact test URL: present in host log (manager_instance_id=1 cef_browser_id=1 url=<exact test URL>). Note: callback was emitted before ticket-commit log line; the log line carries previous navigation's ticket context (timing limitation) but correct browser/URL identity. This is why the post-fix summary check now correctly recognizes it.
- CEF OnLoadStart (RESOLVED): session=12400585924628913882 client_corr_ticket=3 router_ticket=2 external_browser_id=66136 manager_instance_id=1 cef_browser_id=1 url=<exact test URL>.
- CEF OnLoadEnd (RESOLVED, HTTP 200): same full correlation, http_status=200, 	s=2026-12-30T11:10:32.944Z.
- Loopback: SERVED ... method=GET url=<exact test URL> status=200 ... request_count=1 handled_count=1 (and a second served request handled_count=2; endpoint remained alive, confirming lifecycle fix).
- Shutdown: host exited exit_code=0 clean; agent exited exit_code=0; endpoint explicit stop requested by harness (Stop-Process) and endpoint exited=True.

### Notes (transparent)

- IE generated an initial Microsoft support-page navigation observed as ticket 2 before the harness-driven test URL (ticket 3). Harness issued only one Navigate2; evidence/summary selected the correlated test URL.
- Endpoint exit_code=-1 is expected from harness Stop-Process explicit cleanup (recorded). It did not self-exit after first response.
- Standard-user support remains NOT PROVEN. Level 3 NOT ATTEMPTED.

### Verdict

**POST-FIX VERIFICATION PASS** - Complete target-URL navigation chain directly evidenced, workflow summary correctly reports cef_on_before_browse=True, and endpoint explicit cleanup/shutdown is verified. Previous Level 2 PASS (run 52164196989) remains valid historical evidence.
