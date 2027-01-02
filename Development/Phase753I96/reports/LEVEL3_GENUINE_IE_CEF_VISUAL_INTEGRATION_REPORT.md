# Phase 7.5.3 I.9.6 - Level 3 Genuine IE + CEF Visual Integration Report

## 1. Status

- Level 2: PASS (run 52164196989) / POST-FIX VERIFICATION PASS (run 52736982043). Historical results preserved.
- Level 3: **NOT PROVEN / NOT RUN** (implementation prepared; no authorized Level 3 runtime experiment executed).

## 2. Starting point

- Repository: `Playerz-4/ie-reborn`
- Branch: `phase75-ie-integration`
- Starting HEAD inspected: `785e0ae1fa31847c634e93d299712b2c26f7d4f7` (includes Level 2 PASS report + post-fix 1a68fbd)
- Implementation commit: `406960f` (Level 3 plumbing)

## 3. Architecture (intended, needs runtime proof)

- Genuine `iexplore.exe` remains entry point (external process; B2 identity verification preserved).
- Integration Agent (external, per-user) discovers IE window, logs hierarchy, selects content HWND candidate (`Shell DocObject View` parent of `Internet Explorer_Server`, fallback chain), and sends authenticated `BrowserInstance` bind (`content_hwnd`, `ie_pid`) before `NavigationRequest`.
- Phase75C CEF host (`--embedded-host`) validates bound HWND (`IsWindow` + owner PID match), stores per-session binding, creates CEF browser as child of bound IE content HWND (windowed CEF, not OSR), resizes on UI pump. Standalone Level 2 path unchanged.
- No separate CEF top-level window intended; no injection/hooks/BHO/ActiveX/registry/policy changes.

## 4. Files changed (Level 3 plumbing)

- `Development/Phase753I95/src/RebornIeIntegrationAgentI95.cpp` - IE window hierarchy logging + content HWND selection + BrowserInstance bind payload.
- `Development/Phase75C/src/runtime/RebornCefHostRuntime.h` - binding/config fields.
- `Development/Phase75C/src/runtime/RebornCefHostRuntime.cpp` - bind validation/storage, embedded browser creation, resize, session cleanup.
- `Development/Phase75C/src/host/Phase75CHostMain.cpp` - `--embedded-host` mode.
- `Development/Phase753I96/scripts/Run-Level3VisualExperiment.ps1` - controlled experiment harness (prepared).
- `Development/Phase753I96/workflows/level3-genuine-ie-cef-visual-runtime.yml` - gated workflow (prepared).
- `.github/workflows/test-phase753i96-level3-genuine-ie-cef-visual.yml` - dispatchable workflow copy (prepared).
- `Development/Phase753I96/scripts/Start-Level2LoopbackEndpoint.ps1` - visual/interactive test page body (compatible with existing evidence checks).

## 5. Build / regression status

- Phase75C CEF host CI build (run 52745482637): pending at report creation time.
- Existing Level 2 regression tests: not re-run in this session (Level 2 workflow not dispatched).
- New Level 3 binding/lifecycle regression tests: not added yet (gap).

## 6. Security gates (preserved by design)

- CEF 156 pinned + SHA256 gate preserved.
- CEF sandbox ON, no `--no-sandbox`.
- Authenticated named-pipe IPC + DPAPI bootstrap + HMAC-SHA256 + server-issued session IDs preserved.
- Host-owned router tickets / session ownership / B2 genuine IE checks preserved.
- No injection/hooks/BHO/ActiveX/unauthenticated IPC/registry/policy/UAC/Defender/SmartScreen changes.

## 7. Runtime experiment

- **Not dispatched.** Explicit authorization required: `YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT`.
- Workflow prepared: `test-phase753i96-level3-genuine-ie-cef-visual.yml` (gated).

## 8. Evidence gaps (must be closed for PASS)

- No CI build proof for 406960f yet.
- No genuine IE runtime window hierarchy evidence.
- No proof CEF child window is parented inside IE content HWND (`GetParent`/`IsChild`/PID/rect evidence).
- No screenshots showing CEF content inside genuine IE window.
- No mouse/keyboard/focus interaction proof.
- No resize/window-state proof.
- No clean shutdown proof for embedded mode.
- Cross-process HWND parenting / LCIE process separation risk unproven.

## 9. Verdict

**LEVEL 3 NOT PROVEN** - implementation/harness prepared; controlled visual runtime experiment not yet authorized/executed; no direct visual embedding evidence.


---

## 10. Preflight audit (2026-12-30, HEAD 66a4ca6 / tested commit 1bc678d)

### Repository state
- Branch/HEAD at audit start: `phase75-ie-integration` @ `66a4ca6` (clean except pre-existing untracked local artifact dirs). Then preflight commit `1bc678d` pushed.
- Commits present: `406960f` (Level 3 plumbing), `66a4ca6` (gated harness/workflow + embedded_host_mode guard), `1bc678d` (preflight tests/validation/evidence).
- Historical Level 2 reports preserved.

### CI build verification
- Run `52745482637` (ref `phase75-ie-integration`, includes `406960f`): **PASS** x64 (5m1s) + x86 (3m51s). Steps included CEF 156 download/SHA256 verify, configure/build, nav bridge tests, subprocess dispatch probe, real child-process dispatch test (sandbox ON), runtime regression tests (sandbox ON), real CEF host+authenticated IPC smoke (sandbox ON), clean shutdown.
- Run `52746406486` (ref `phase75-ie-integration`, commit `66a4ca6`): **x64 PASS** (4m2s, all steps green). **x86 FAIL** (4m24s) at `Real CEF child-process dispatch test (sandbox ON, actual bootstrap child)` with `REAL_CHILD_DISPATCH_DONE pass=0` / exit 30. Log shows browser created, OnLoadEnd http_status=200, clean shutdown, but observed child PIDs (4832,6188) had empty cmdline/type and no early-entry markers in diag file (diag captured utility child 2304/6812 entries); appears to be child-observability flake on x86 runner, not caused by Level 3 code changes. `Run runtime regression tests` was skipped after that failure; smoke step still showed success in summary but job failed overall.
- Run `52751587619` (ref `phase75-ie-integration`, commit `1bc678d`, Build Phase 7.5.3C CEF Host Runtime): **dispatched**, not completed in-session.

### Code audit (Level 3 path)
- Agent: logs IE window hierarchy, selects content HWND (prefers `Shell DocObject View` parent of `Internet Explorer_Server`; fallbacks), sends authenticated `BrowserInstance` bind (`content_hwnd` + `ie_pid`) before `NavigationRequest`.
- Host: validates binding with `ValidateEmbeddedContentHwnd` (IsWindow, GetWindowThreadProcessId, expected PID match, non-empty rect). Rejects invalid/destroyed/PID-mismatched HWNDs; emits `BROWSER_BINDING_REJECTED` reason. Stores per-session binding under mutex; session ownership checked. Embedded mode requires validated binding (no fallback to standalone/initial parent). Revalidates before browser creation. Emits `EMBEDDED_BROWSER_WINDOW` evidence (cef_hwnd, parent_hwnd, expected_parent, is_child, rect).
- Host main: `--embedded-host` skips standalone window/initial browser; message loop pumps CEF + IPC.
- Gaps/risk: CEF HWND may not exist at CreateBrowser return time (async) — logged as pending; resize pump handles later. Cross-process parent-child (IE content process vs host process) unproven. IsWindow+PID is necessary but not sufficient against HWND/PID reuse race. No dedicated runtime-state test for conflicting binding/session isolation beyond existing runtime ownership checks. No embedded lifecycle integration test.

### Tests added (1bc678d)
- `Development/Phase75C/tests/window_binding_tests.cpp` (`Phase75CWindowBindingTests`): real Win32 windows created by test process. Covers valid same-process HWND accepted; null rejected; PID mismatch rejected; missing expected PID rejected; destroyed HWND rejected; bogus handle rejected.
- Wired into `build-phase75c-cef-host.yml` build/run/fail-gate/artifacts.

### Workflow/harness audit
- `test-phase753i96-level3-genuine-ie-cef-visual.yml`: explicit authorization gate (`YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT`), one genuine x64 IE, one agent, one authenticated session, one Phase75CHost `--embedded-host`, CEF 156 SHA256 gate, sandbox ON, one loopback endpoint, one Navigate2, screenshots/logs uploaded. No automatic retry. Not dispatched.
- Harness gaps: captures one screenshot only (no resized/maximized pair), no independent HWND parent/child machine-readable dump, no mouse/keyboard/focus interaction evidence, no resize action, no explicit GetParent/IsChild verification outside host log line. Interaction evidence will require careful runtime procedure.

### Security / Level 2 compatibility
- No `--no-sandbox`, no CEF hash/pin change, no unauthenticated IPC, no injection/hooks/BHO/ActiveX, no policy/registry/UAC/Defender/SmartScreen changes. Embedded path gated by `embedded_host_mode`; standalone Level 2 path preserved.

### Preflight verdict
**LEVEL 3 PREFLIGHT PARTIAL**

Ready: x64 build/tests green for 406960f/66a4ca6, real HWND validation helper+tests added, gated workflow/harness present, security gates preserved, no runtime dispatch performed.
Not ready/proven: x86 66a4ca6 real-child-dispatch flake needs clean confirmation; 1bc678d CI not completed in-session; no runtime window hierarchy/binding evidence; no visual embedding proof; no interaction/resize/lifecycle runtime proof; cross-process parenting risk unresolved.


---

## 11. Preflight completion pass (2026-12-30, HEAD 282efde -> d6355a7)

### CI 52751587619 (commit 1bc678d) - inspected
- Result: **PASS** x64 (4m28s) + x86 (5m1s).
- x64: nav bridge tests PASS; window binding tests PASS (ALL PASS); subprocess dispatch probe PASS; real child-process dispatch PASS (sandbox ON); runtime regression PASS; real CEF host+authenticated IPC smoke PASS; clean shutdown.
- x86: nav bridge tests PASS; window binding tests PASS (ALL PASS, including valid/null/pid-mismatch/missing-expected-pid/destroyed/bogus cases); subprocess dispatch probe PASS; real child-process dispatch PASS; runtime regression PASS; real CEF host+authenticated IPC smoke PASS; clean shutdown.
- CEF 156 SHA256 gate: preserved by workflow (same gate as prior passing runs). Sandbox ON (no --no-sandbox).

### 52746406486 x86 failure (commit 66a4ca6) - cause analysis
- x64 PASS; x86 FAIL at Real CEF child-process dispatch test.
- Evidence in log: browser created (OnAfterCreated), OnLoadEnd http_status=200 for target file URL, 3 child processes observed, clean CEF shutdown (all_closed=1, SHUTDOWN_END clean=1). Failure was REAL_CHILD_DISPATCH_DONE pass=0 / rc=30.
- Child evidence showed two observed child PIDs (4832,6188) with empty CHILD_TYPE/CHILD_CMDLINE and no early-entry/return markers matched; diag file contained markers for utility children (2304, 6812) including return. This indicates child-process command-line inspection/marker-to-PID correlation brittleness on that run, not a confirmed missing CEF subprocess dispatch (actual navigation/load succeeded). Not labeled harmless without evidence; full x86 sequence passed on subsequent run 52751587619 (1bc678d) including real child dispatch.
- No CEF subprocess verification was weakened.

### Additional hardening (d6355a7)
- window_binding_tests.cpp: added TOCTOU case (valid -> DestroyWindow -> revalidate rejected) and owner-PID sanity check.
- Run-Level3VisualExperiment.ps1: captures window hierarchy dumps (before resize/maximized), normal/maximized/restored screenshots, best-effort maximize/restore via Win32 window APIs, expanded summary checks (window_hierarchy_logged, embedded_browser_window_evidence, screenshot presence). No global input injection added.

### Build dispatched
- 52755851617 (Build Phase 7.5.3C CEF Host Runtime, ref phase75-ie-integration, d6355a7): dispatched; not completed in-session.

### Remaining gaps (blocking READY)
- 52755851617 result not confirmed in-session (low-risk code/test/harness-only delta).
- Runtime genuine-IE embedding still unproven (no authorized run): no real IE content HWND hierarchy evidence, no actual CEF-child-inside-IE proof, no screenshots, no real mouse/keyboard/focus proof, no resize/lifecycle runtime proof.
- Harness collects window dumps/screenshots/logs but cannot prove interactive mouse/keyboard/focus without the authorized runtime procedure; interaction remains to be demonstrated in the gated experiment.
- Cross-process windowed CEF child parenting inside IE/LCIE remains an unproven runtime risk.

### Preflight verdict
**LEVEL 3 PREFLIGHT PARTIAL**

CI/build/test baseline is green on inspected runs (52745482637 PASS x64/x86; 52751587619 PASS x64/x86 including window-binding tests). Harness/evidence collection improved. Level 3 visual runtime experiment NOT dispatched (authorization not provided). Level 3 remains NOT PROVEN.


---

## 12. Authorized Level 3 runtime experiment (2026-12-30)

Authorization: `YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT` (provided by user).

### Dispatch attempts (same controlled scope)
- 52758240494 (9e40fa9): build-config failure before experiment - workflow used `-DIE_REBORN_CEF_ROOT` but CMake expects `-DCEF_ROOT`. Fixed.
- 52758641298 (9e40fa9): workflow script failure before experiment - `$host` PowerShell automatic variable collision. Fixed.
- 52759602122 (7f824f5): harness script failure before experiment - stray quote syntax error and `$host` variable in harness. Fixed.
- 52760652617 (b10c166): harness ran partially; host started (embedded CEF init OK, sandbox=1) but harness crashed on `$host` variable before agent/IE steps. Artifact captured partial host logs only.
- 52761710547 (f7717da): first real execution but agent produced 0-byte logs; no IPC attach. Root cause: agent crashed before first log due to `std::filesystem::create_directories("")` on empty parent path for default log filename. Fixed in d96e57b.
- 52767575467 (d96e57b): first meaningful runtime experiment (completed, artifact captured).

### Run 52767575467 evidence (commit d96e57b)
- Host: started embedded mode, `CefInitialize_DONE ok=1`, `HOST_READY sandbox=1 ipc=1 embedded=1`, no initial browser. Sandbox warning: `Sandbox cannot access executable ... Phase75CHost.exe ... Access is denied (0x5)` (needs investigation).
- Agent: started, connected (3 SESSION_OPENED events, sessions 551207346559320310/6061278555234488475/2907874743013683547), discovered/verified genuine IE (x64, Microsoft-signed, iexplore.exe), attached DWebBrowserEvents2, logged window hierarchy.
- IE: genuine IEFrame hwnd=0x20192 pid=1852. Content HWND selected: Shell DocObject View hwnd=0x2029C (parent of Internet Explorer_Server hwnd=0x2029A) pid=5980 (LCIE tab process). Agent reason=`selected=Shell DocObject View(parent of Internet Explorer_Server)`.
- Bind: agent sent BrowserInstanceBind browser=131474 content_hwnd=131740 ie_pid=1852. Host rejected: `BROWSER_BINDING_REJECTED ... reason=pid_mismatch` (host compared content HWND owner PID 5980 vs claimed ie_pid 1852).
- Navigation: agent sent NavigationRequest (url=http://127.0.0.1:31337/phase753-level2/l3-visual-20261230). Host validated request (`url_valid=1 session_ownership=verified duplicate=0`) but no CEF browser/dispatch/load occurred (embedded mode requires valid binding).
- Loopback: served HTTP 200 to 127.0.0.1 (IE itself loaded page). IE emitted NavigateComplete2/DocumentComplete.
- Visual: screenshots captured (normal/maximized/restored) but show IE's own rendering (not CEF). No CEF child embedded in IE content area. No CEF OnLoadEnd.
- Resize/window evidence: window dumps captured; no embedded CEF child HWND evidence.

### Root cause (diagnosed)
LCIE process separation PID mismatch. Agent passes top-level IE frame PID (1852) as `ie_pid` in bind, but selected content HWND (Shell DocObject View / Internet Explorer_Server) is owned by a different IE tab/content process (5980). Host validation enforces owner PID == claimed PID and rejects. The binding contract must carry/validate the content HWND owner PID (or otherwise prove the owner is a genuine IE process) while preserving session/genuine-IE trust.

### Level 3 verdict
**LEVEL 3 NOT PROVEN (runtime experiment executed, embedding not achieved).**

Proven: genuine IE launch/identity, authenticated IPC, window hierarchy discovery, bind+nav message path, host-side bind rejection (safety worked), controlled endpoint served. Not proven: valid binding accepted, CEF browser created inside IE content area, CEF-rendered content visible, HWND parent/child embedding, input/focus/resize, clean embedded lifecycle.


---

## 13. LCIE / sandbox / session follow-up (2026-12-30, commit b74560c)

### Blocker A - LCIE PID mismatch (addressed in code)
- Root cause confirmed by run 52767575467: IEFrame pid=1852, content HWND (Shell DocObject View / Internet Explorer_Server) owned by LCIE tab process pid=5980. Agent sent frame PID as ie_pid; host rejected (owner PID != claimed PID).
- Fix (agent): send content HWND owner PID as binding PID (ie_pid = content owner PID), include frame_pid separately, and verify content process identity with VerifyGenuineIeProcess when it differs from verified frame process. If content process not verified, binding is not sent.
- Fix (host): keep HWND+owner-PID validation/revalidation; add defense-in-depth owner process image name check (iexplore.exe). This accepts LCIE tab iexplore.exe processes while rejecting unrelated process names.
- Tests: added wrong-process-name rejection and test-mode override cases in window_binding_tests.cpp. Full CI pending (run 52788246364).

### Blocker B - CEF sandbox executable-access warning (partially investigated)
- Warning reproduced in run 52767575467: Sandbox cannot access executable ... Phase75CHost.exe ... Access is denied (0x5) while CefInitialize_DONE ok=1 and HOST_READY sandbox=1 embedded=1.
- No code change made. Exact broker/target process and required access not isolated in this session; needs dedicated log/artifact inspection with CEF sandbox diagnostics. Not treated as harmless.

### Blocker C - 3 SESSION_OPENED events (partially investigated)
- Run 52767575467 showed 3 sessions for same agent PID at ~60s intervals (551207346559320310, 6061278555234488475, 2907874743013683547). Harness was waiting for IPC_SESSION_READY in wrong file (agent.log stdout redirect) while agent wrote to agent-run.log; this explains harness timeout/missed readiness. Reconnect/root cause of repeated sessions not fully isolated (possible agent reconnect/host timeout behavior).
- Harness fix: wait/read readiness/advise from agent-run.log.

### CI
- Normal build workflow dispatched: 52788246364 (phase75-ie-integration, b74560c) - not completed in-session.

### Preflight verdict
**LEVEL 3 PREFLIGHT PARTIAL**

LCIE binding contract/code adjusted and tests extended, but no new CI result yet, no new authorized runtime experiment, sandbox warning unresolved, session multiplicity not fully root-caused. Level 3 remains NOT PROVEN.


---

## 14. Preflight completion pass (2026-12-30, d9aca63)

### CI verification
- 52788246364 (Build Phase 7.5.3C CEF Host Runtime, commit b74560c): FAIL x64+x86. Failure: Run window binding unit tests - "transient initially valid" / FAILURES=1. Cause: TOCTOU test case missing required_process_name = selfExe after default iexplore.exe guard was added.
- 52813067438 (same workflow, commit d9aca63): PASS x64 (3m51s) + x86 (3m7s). Includes nav bridge tests, window binding tests, subprocess dispatch probe, real CEF child-process dispatch (sandbox ON), runtime regression (sandbox ON), real CEF host+authenticated IPC smoke (sandbox ON), clean shutdown. Includes LCIE binding fix + test fix.

### Blocker A (LCIE frame/content binding) - code-fixed, CI-green, runtime-unproven
- Evidence: run 52767575467 showed IEFrame pid 1852, content Shell DocObject View/Internet Explorer_Server pid 5980 (LCIE). Host correctly rejected mismatched claim.
- Agent: now sends content HWND owner PID as binding PID and frame_pid separately; verifies content process with VerifyGenuineIeProcess when PIDs differ; withholds bind on verification failure.
- Host: revalidates HWND + owner PID; adds iexplore.exe process-image-name defense-in-depth guard (rejects unrelated process names).
- Tests: valid/null/PID-mismatch/missing-PID/destroyed/bogus/TOCTOU/wrong-process-name/empty-name-test-mode covered; CI PASS x64+x86 (52813067438).
- Remaining: no host-side Authenticode verification of content PID (relies on authenticated agent + agent-side VerifyGenuineIeProcess + host exe-name guard). No genuine IE LCIE runtime proof.

### Blocker B (CEF sandbox executable-access warning) - unresolved
- Warning from run 52767575467: "Sandbox cannot access executable ... Phase75CHost.exe ... Access is denied (0x5)"; CEF still reported CefInitialize_DONE ok=1 / sandbox=1.
- No fix applied. Not classified harmless. Requires dedicated sandbox/ACL diagnosis.

### Blocker C (repeated SESSION_OPENED) - partially mitigated, unresolved
- Run 52767575467: 3 SESSION_OPENED for same agent PID at ~60s intervals.
- Harness bug fixed: wait/read IPC_SESSION_READY and EVENT_ADVISE_SUCCESS from agent-run.log (not stdout redirect). This removes a harness observation cause.
- Underlying reconnect/session-multiplicity cause not isolated with direct host disconnect evidence. Not hidden.

### Final preflight verdict
**LEVEL 3 PREFLIGHT PARTIAL**

CI green for current code (52813067438, d9aca63, x64+x86). Blocker A code-fixed/tested but not runtime-proven. Blocker B unresolved. Blocker C partially mitigated but not fully root-caused. No Level 3 runtime experiment dispatched. Level 3 remains NOT PROVEN.


---

## 15. Blocker B/C deep diagnosis (2026-12-31, a183b1b)

### Baseline
- HEAD at start: b37d249 (phase75-ie-integration). No newer commits before this pass. Working tree clean except pre-existing untracked artifact/build dirs.
- Latest green CI before this pass: 52813067438 (d9aca63, x64+x86 PASS).

### Blocker B - CEF sandbox executable-access warning (UNRESOLVED)
- Original evidence (52767575467, d96e57b): "Sandbox cannot access executable ... Phase75CHost.exe ... Access is denied (0x5)"; same run logged CefInitialize_DONE ok=1 and HOST_READY sandbox=1 embedded=1.
- Investigation: warning string is from Chromium sandbox code (sandbox_win.cc executable access check). No CEF source in repo to trace line-level call in this environment; no symbolized stack captured. In that run no CEF browser was created (binding rejected before browser creation), so sandboxed child-process launch under this warning was not exercised.
- Diagnostics/fix: none applied (insufficient evidence for a safe targeted fix). No sandbox weakening, no --no-sandbox, no permission broadening.
- Status: UNRESOLVED. Source family identified (Chromium sandbox executable access check), but exact operation/access-rights/token/impact not proven.

### Blocker C - repeated SESSION_OPENED (ROOT CAUSE ESTABLISHED, code-fixed, CI-green, runtime-unproven)
- Original evidence (52767575467): 3 SESSION_OPENED for same agent PID at ~60s intervals (551207346559320310, 6061278555234488475, 2907874743013683547).
- Root cause (code evidence): server idle_timeout_ms defaults to 60000ms (Development/Phase75/src/ipc/IpcAuth.h). Server message loop closes connection when idle_left == 0 (IpcServer.cpp). IpcClient had no keepalive/heartbeat and only sent queued messages; agent reconnects on disconnect and server issues a new authenticated session ID per connection. The ~60s interval matches idle_timeout_ms.
- Fix (a183b1b): added kHeartbeat (client->server) / kHeartbeatAck (server->client) protocol messages; server acks heartbeat and treats it as activity (no nav bump); client WriterLoop sends heartbeat every 15s when idle. Auth/HMAC/session validation unchanged; no timeout relaxation.
- Harness: prior pass already fixed readiness/advise wait to agent-run.log.
- CI: 52935977965 (Build Phase 7.5.3C CEF Host Runtime, a183b1b) PASS x64 (5m0s) + x86 (5m9s), including authenticated IPC smoke and runtime regression.
- Remaining: no dedicated 90s-idle no-reconnect regression test added; no new genuine runtime evidence showing single active session over time. Duplicate-session prevention on reconnect is not separately enforced (reconnect still creates new session ID by design).
- Status: PARTIAL (root cause established, fix implemented, CI green; runtime demonstration pending).

### Blocker A
- Preserved: code-fixed / CI-green / runtime-unproven (no changes in this pass).

### CI evidence
- 52813067438 (d9aca63) PASS x64+x86.
- 52935977965 (a183b1b) PASS x64+x86.

### Final preflight verdict
**LEVEL 3 PREFLIGHT PARTIAL**

Blocker C root cause established and heartbeat fix CI-green, but not runtime-demonstrated. Blocker B unresolved. Blocker A preserved. No Level 3 runtime experiment dispatched. Level 3 remains NOT PROVEN.

---

## 16. Blocker B diagnosis + narrow LPAC ACL staging fix (2026-12-31, local working copy)

### Baseline
- HEAD: `4778bb6` (`phase75-ie-integration`, clean tracked state except pre-existing untracked artifact/build dirs). No new commits before this diagnosis.
- Latest green normal CI before this pass: `52935977965` (`a183b1b`, Build Phase 7.5.3C CEF Host Runtime, x64+x86 PASS).
- Constraint honored: **no** Level 3 visual runtime experiment dispatched (`test-phase753i96-level3-genuine-ie-cef-visual.yml` not run). No sandbox weakening.

### Symptom (original evidence, unchanged)
- Run `52767575467` (`d96e57b`, artifact `level3-genuine-ie-cef-visual-evidence`), host.err.log:
  - `[2352:2540:1230/142104.874:ERROR:sandbox\policy\win\sandbox_win.cc:805] Sandbox cannot access executable D:\a\ie-reborn\ie-reborn\build\phase75c-x64\Release\Phase75CHost.exe. Check filesystem permissions are valid. See https://bit.ly/31yqMJR.: Access is denied. (0x5)`
  - Followed by `Unexpected on_device_model service disconnect` from the same browser process.
- Same run also logged `CefInitialize_DONE ok=1` and `HOST_READY ... sandbox=1 ipc=1 embedded=1` (initialization succeeded; warning occurred later, ~3 minutes after ready, during the run). No CEF browser was created in that run because Blocker A (LCIE PID mismatch) rejected binding before embed.

### Source-path confirmation (Chromium 156.0.8078.149 / CEF 156.0.35)
- Fetched `chromium/src` tag `156.0.8078.149`, file `sandbox/policy/win/sandbox_win.cc` (function `SandboxWin::AddAppContainerProfile`, lines ~796-812):
  - Computes `program = command_line.GetProgram()`.
  - Performs `config->GetAppContainer()->AccessCheck(program.value(), base::win::SecurityObjectType::kFile, GENERIC_READ | GENERIC_EXECUTE, &granted_access, &granted_access_status)`.
  - On failure logs the exact "Sandbox cannot access executable ..." message and returns `SBOX_ERROR_CREATE_APPCONTAINER_ACCESS_CHECK`.
- Interpretation (evidence-bounded): this is an AppContainer sandbox executable-access check for `GENERIC_READ|GENERIC_EXECUTE` on the target executable. It is not a generic "sandbox disabled" failure; it is a permission/access-check failure for an AppContainer-sandboxed process launch path. The adjacent `on_device_model` disconnect is consistent with an AppContainer-enabled sandboxed service attempt (`kOnDeviceModelExecution` is AppContainer-enabled in this source), but this diagnosis does **not** claim on-device-model is the only affected sandbox type.

### Root cause (confirmed)
- The Level 3 gated workflow (`.github/workflows/test-phase753i96-level3-genuine-ie-cef-visual.yml`) builds in job `build` and sets CEF LPAC ACLs during build (`SET_LPAC_ACLS(...)` in CMake; build log shows `Setting LPAC ACLs...`). It then uploads `build/phase75c-x64/Release/**` as an artifact and downloads it in job `level3`.
- GitHub Actions artifact upload/download does **not** preserve NTFS ACLs. The downloaded runtime directory loses the LPAC read/execute ACE applied at build time.
- The normal Phase75C CI (`build-phase75c-cef-host.yml`) builds and runs smoke tests in the same job; ACLs are still present. Grep of run `52935977965` logs shows `Setting LPAC ACLs...` and `CefInitialize_DONE ok=1` with **no** `Sandbox cannot access executable` / `Access is denied (0x5)` match. This matches the ACL-loss-on-artifact-transfer cause.

### Fix applied (narrow, no sandbox weakening)
- Added `Development/Phase753I96/scripts/Apply-CefRuntimeLpAc.ps1`:
  - Grants `S-1-15-2-2:(OI)(CI)(RX)` (ALL RESTRICTED APPLICATION PACKAGES, read+execute, inherited to objects/containers) on a dedicated runtime directory only.
  - No write/modify/full control. No broad paths/users. Accepts a runtime directory or an executable path (resolves to parent dir). Fails loudly on missing path / icacls failure.
- Wired into staging flows:
  - `.github/workflows/test-phase753i96-level3-genuine-ie-cef-visual.yml`: apply LPAC ACLs to `build\phase75c-x64\Release` after artifact download, before running the experiment.
  - `Development/Phase753I96/scripts/Run-Level3VisualExperiment.ps1`: defensively apply LPAC ACLs to the host executable's runtime directory before launching the sandboxed host.
  - `.github/workflows/build-phase75c-cef-host.yml`: defensively apply LPAC ACLs before x64/x86 smoke/probe steps (exercises helper on both architectures in normal CI).

### Verification status
- Source diagnosis: **CONFIRMED** (exact Chromium 156.0.8078.149 source line/function/access mask/error code).
- Artifact ACL-loss cause: **CONFIRMED** by workflow structure + build logs + symptom location (cross-job artifact download) + absence in same-job CI smoke logs.
- Fix correctness: **PLAUSIBLE / NARROW** (matches CEF LPAC ACL intent and Chromium AppContainer AccessCheck requirement: GENERIC_READ|GENERIC_EXECUTE for the sandboxed process context; uses S-1-15-2-2 RX only).
- x64/x86 CI smoke with sandbox active after fix: **PENDING** (not run in this local pass; push/CI needed).
- Level 3 gated workflow rerun after fix: **NOT DISPATCHED** (requires fresh explicit authorization; no prior authorization reused).

### Blocker B classification
**PARTIALLY RESOLVED (root cause confirmed; narrow LPAC RX runtime-dir ACL staging fix applied in workflow/script/CI; runtime/CI proof pending; no Level 3 dispatch).**

### Remaining blockers / status (unchanged except B detail)
- Blocker A: `CODE-FIXED / CI-GREEN / RUNTIME-UNPROVEN` (LCIE content-PID binding; no host Authenticode verification of content PID; no genuine LCIE runtime proof).
- Blocker B: **PARTIALLY RESOLVED** as above (not classified harmless; no sandbox weakening).
- Blocker C: `ROOT CAUSE ESTABLISHED / HEARTBEAT FIX CI-GREEN / LONG-DURATION RUNTIME-UNPROVEN`.
- Level 3 visual embedding: **NOT PROVEN**. No new runtime experiment evidence.

---

## 17. Blocker B artifact-transfer verification (2026-12-31, CI-verified)

### Baseline / scope
- Starting HEAD: `4778bb6` (`phase75-ie-integration`), clean tracked state; existing uncommitted Blocker B changes preserved.
- Fix commits pushed to `phase75-ie-integration` (no force push): `b17a4fd` (helper/workflows/report section 16), `3ec47fe` (workflow RX-check fix), `b822089` (workflow artifact-path fix). Final HEAD: `b822089`.
- **No Level 3 visual runtime experiment dispatched.** `test-phase753i96-level3-genuine-ie-cef-visual.yml` was not run. No sandbox weakening.

### Helper verification (Apply-CefRuntimeLpAc.ps1)
- Applies `*S-1-15-2-2:(OI)(CI)(RX)` via `icacls.exe /grant ... /T /C` to a dedicated runtime directory only (or exe parent). No write/modify/full control.
- Verifies resulting ACL contains S-1-15-2-2 / ALL RESTRICTED APPLICATION PACKAGES and RX; rejects dangerous grants (F/M/W/GW/WDAC) for that SID. Fails loudly on missing path / icacls nonzero / verification failure.
- Idempotent (reapply succeeds). Local verification on Windows: apply=PASS, reapply=PASS, nonexistent path=FAIL (exit 1). Local zip/unzip simulation (supporting, not GitHub artifact boundary): before_zip=True, after_unzip=False, after_restore=True.

### Normal CI (same-job, defense-in-depth)
- Run `53092488968` (Build Phase 7.5.3C CEF Host Runtime, head `b17a4fd`) **SUCCESS** x64+x86. Includes LPAC helper step + existing subprocess-dispatch/real-child-dispatch/runtime-regression/authenticated IPC smoke (sandbox ON).

### Artifact-transfer regression (real build->upload->download boundary)
Workflow: `.github/workflows/test-phase75c-lpac-artifact-transfer.yml` ("Test Phase75C LPAC artifact-transfer (Blocker B verification)").
- Passing run: `53094189260` (head `b822089`) **SUCCESS**.
- Jobs: Build+stage (x64) SUCCESS, Build+stage (x86) SUCCESS, Download+restore+smoke (x64) SUCCESS, Download+restore+smoke (x86) SUCCESS.
- Non-passing attempts (workflow bugs, fixed before passing run): `53092489133` (`b17a4fd`) failed producer per-file ACL check (expected `(OI)(CI)(RX)` but inherited file ACE reported as `(I)(RX)`); `53093267180` (`3ec47fe`) failed consumer path assumption (`artifact-runtime/build/...` instead of artifact-runtime root layout). No product/runtime code changed for these fixes.

#### Producer (before upload, both arches)
- Producer applied helper and verified: `PRODUCER_ACL_VERIFIED=PASS` (x64/x86).
- Producer ACL (Phase75CHost.exe, Phase75CIpcHostSmokeTests.exe, libcef.dll): included `APPLICATION PACKAGE AUTHORITY\ALL RESTRICTED APPLICATION PACKAGES:(I)(RX)` (inherited from directory grant) plus normal Admin/SYSTEM/Users ACEs.

#### Consumer before restore (after artifact download, both arches) — transfer effect measured
- x64: `LPAC_PRESENT_BEFORE_RESTORE_Phase75CHost.exe=False`, `...Phase75CIpcHostSmokeTests.exe=False`, `...libcef.dll=False`, `LPAC_PRESENT_BEFORE_RESTORE_ANY_MISSING=True`.
- x86: same (all False, ANY_MISSING=True).
- Observed downloaded ACEs before restore: BUILTIN\Administrators/NT AUTHORITY\SYSTEM/BUILTIN\Users (and Authenticated Users on x64) only; **no ALL RESTRICTED APPLICATION PACKAGES / S-1-15-2-2 ACE**. This confirms GitHub Actions artifact upload/download dropped the LPAC ACE.

#### Consumer after restore (both arches)
- Helper reapplied on downloaded runtime dir; `CONSUMER_ACL_VERIFIED=PASS` (x64/x86).
- Restored ACLs show `APPLICATION PACKAGE AUTHORITY\ALL RESTRICTED APPLICATION PACKAGES:(I)(RX)` on Phase75CHost.exe, Phase75CIpcHostSmokeTests.exe, libcef.dll. No write/modify/full-control grant to LPAC SID.

### Post-restoration CEF smoke (downloaded runtime, sandbox ON)
Evidence from run `53094189260` artifacts (`blocker-b-lpac-evidence-x64/x86`):

| Check | x64 | x86 |
|---|---|---|
| Producer ACL verified | PASS | PASS |
| Consumer LPAC present before restore | False (missing) | False (missing) |
| Consumer ACL restored/verified | PASS | PASS |
| CEF init evidence (`CEF_INIT_OK`) | True | True |
| Real child dispatch | PASS (`REAL_CHILD_DISPATCH_RESULT=PASS`) | PASS |
| Verified child present | True (`CHILD_VERIFIED_PRESENT=True`, `VERIFIED_CHILD_COUNT=1`, `CHILD_PROCESS_COUNT=5`) | True |
| Recursive browser init / fork storm | 0 / 0 | 0 / 0 |
| Runtime regression (downloaded runtime) | PASS (workflow step) | PASS |
| Authenticated IPC smoke (downloaded runtime) | PASS (workflow step) | PASS |
| Clean shutdown | PASS (`SHUTDOWN_CLEAN=1`) | PASS |
| Historical warning `Sandbox cannot access executable` | 0 hits | 0 hits |
| `SBOX_ERROR_CREATE_APPCONTAINER_ACCESS_CHECK` | 0 hits | 0 hits |

Additional sandbox/dispatch evidence: `sandbox_info=present` in runtime diag for smoke modes; real CEF bootstrap child processes launched/exited (child exe = Phase75CIpcHostSmokeTests.exe, early entry/return/lifecycle observed for verified child). `HOST_READY sandbox=1` string was not emitted by these smoke-test modes (warning-scan marker `HOST_READY_SANDBOX1=False`), so this is **not** used as proof; sandbox evidence is based on sandbox_info-present build/config + real bootstrap child dispatch + no AppContainer access-check failure.

### Limits / honesty
- No direct AppContainer token / LPAC capability / DACL-SACL token inspection of child processes was captured. Sandbox enforcement is evidenced indirectly (sandbox-on build, sandbox_info present, real child-process dispatch through bootstrap, clean shutdown, no SBOX_ERROR_CREATE_APPCONTAINER_ACCESS_CHECK / no "Sandbox cannot access executable").
- The original Level 3 run where the warning was observed did not reach CEF browser creation because Blocker A rejected bind first; this verification proves the transfer-loss cause and post-restore smoke on downloaded runtime, not a full Level 3 embedded visual run.
- `phase73e_cef.log` was not present in the collected consumer workspace (`FILE_MISSING=phase73e-cef-*.log` in warning scan); warning scan covered the smoke logs, runtime diag, and child-dispatch diag.

### Blocker B verdict
**RESOLVED** (for the diagnosed Blocker B symptom/cause: artifact-transfer NTFS ACL loss causing Chromium 156 AppContainer executable access-check failure).

Justification: artifact transfer boundary exercised (x64+x86); producer ACL verified; consumer ACL measured missing before restore and restored after helper; post-restoration real CEF child-process dispatch + runtime regression + authenticated IPC smoke passed on downloaded runtimes (x64+x86); historical warning/SBOX_ERROR_CREATE_APPCONTAINER_ACCESS_CHECK absent; no sandbox weakening / no security-policy broadening. Remaining sandbox-token inspection is an evidence limit, not an observed failure.

### Other blocker status (unchanged)
- Blocker A: `CODE-FIXED / CI-GREEN / RUNTIME-UNPROVEN`.
- Blocker C: `ROOT CAUSE ESTABLISHED / HEARTBEAT FIX CI-GREEN / LONG-DURATION RUNTIME-UNPROVEN`.
- Level 3 visual embedding: **NOT PROVEN**. No Level 3 visual experiment dispatched.

---

## 18. Blocker C heartbeat/session stability verification (2027-01-01, CI-verified)

### Baseline / scope
- Starting HEAD: `1865c4a` (`phase75-ie-integration`), clean tracked state.
- Verification commit: `8ce2418` (`test(phase75): prove IPC heartbeat keeps authenticated session alive`) pushed to `phase75-ie-integration`.
- **No Level 3 visual runtime experiment dispatched.** `test-phase753i96-level3-genuine-ie-cef-visual.yml` was not run. No genuine IE / Integration Agent / embedded host controlled visual attempt launched. No previous authorization reused.
- Blocker B fix preserved (LPAC helper/workflows unchanged by this pass).

### Heartbeat implementation (code-inspected)
- Production policy (`IpcSecurityPolicy`): `idle_timeout_ms=60000`, `session_ttl_ms=300000`, `auth_timeout_ms=10000`, `io_timeout_ms=5000`. Unchanged.
- Client (`IpcClient::WriterLoop`): sends `kHeartbeat` when idle (wait-until 15s idle window), with `NewMessageId()` and current authenticated `session_id`. After normal application traffic is sent, the idle-heartbeat timer is reset (small correctness fix in `8ce2418`; previously only reset after heartbeat send).
- Server (`IpcServer::ConnectionLoop`): receives frames in 1s slices; updates `last_activity_ms` on any received valid frame; rejects mismatched session/type/seen-message/expired session before heartbeat handling; for `kHeartbeat` increments `heartbeats_received`, sends `kHeartbeatAck` (same `message_id`, same `session_id`), increments `heartbeat_acks_sent`; heartbeat is not counted as navigation and does not create/open a session.
- Protocol: `kHeartbeat` is client->server only; `kHeartbeatAck` is server->client only. `ValidateMessage` requires `message_id!=0`, `session_id!=0`, empty payload, no ticket/browser fields. Malformed/invalid messages rejected by deserialize/validation.
- Auth/session ownership: unchanged. Heartbeat is processed only inside an already-authenticated session loop and is subject to same session-id, type, dedupe (`MarkMessageSeen`), and expiry checks.

### Real 90-second authenticated named-pipe idle test (principal evidence)
Test: `Development/Phase75/tests/ipc_heartbeat_tests.cpp` (`Phase75IpcHeartbeatTests`), real `IpcServer` + real `IpcClient` over Win32 named pipe, normal handshake, default policy (60s idle timeout), no application messages during idle window.

| Arch (run 53098148348, head 8ce2418) | x64 | x86 |
|---|---:|---:|
| Result | PASS (90 checks, 0 failures) | PASS (90 checks, 0 failures) |
| Elapsed idle window | 95425 ms | 95651 ms |
| Initial/final session ID | 1132768188873288124 / same | 12968932581773660435 / same |
| SESSION_OPENED count | 1 | 1 |
| SESSION_CLOSED during idle | 0 | 0 |
| Client heartbeat acks observed | 6 | 6 |
| Server heartbeats received | 6 | 6 |
| Server heartbeat acks sent | 6 | 6 |
| Expired rejections | 0 | 0 |
| Unexpected disconnects | 0 | 0 |
| Active session after idle | 1 (same session) | 1 (same session) |
| Graceful disconnect cleanup | original session closed, active sessions=0 | original session closed, active sessions=0 |

### Reconnect test (controlled disconnect, same test binary)
| Arch | x64 | x86 |
|---|---:|---:|
| Original session ID | 4836956789833714989 | 5526666918526831111 |
| Replacement session ID | 1452621171499524481 | 7285237442450973892 |
| New session != old session | yes | yes |
| SESSION_OPENED count | 2 | 2 |
| SESSION_CLOSED count | 2 | 2 |
| Active session after recovery | 1 | 1 |
| Old session invalidated before replacement active | yes (disconnect observed, active sessions=0 before reconnect) | yes |
| New session authenticated/usable | yes (post-reconnect message accepted; client connected) | yes |

### Edge/failure cases (same test binary, deterministic)
- Heartbeat protocol validation: kHeartbeat client->server only, kHeartbeatAck server->client only; malformed payload/ticket/browser/session_id/message_id rejected; serialize/deserialize round-trip OK.
- Wrong session ID heartbeat on authenticated raw peer: rejected (`protocol_rejections` incremented), session cleaned up.
- Malformed heartbeat payload (raw frame): rejected by server validation/deserialize path.
- Heartbeat after explicit SessionTerminate: session inactive; follow-up heartbeat not accepted as active session (no new session).
- Duplicate heartbeat message_id: first accepted/acked, duplicate rejected (`protocol_rejections` incremented).
- Host shutdown during connected idle client: client disconnects/cleanup without hang.
- Client shutdown during heartbeat window: server cleans up active session.

Not fault-injected in this pass: delayed/lost heartbeat ack on the wire (would require transport fault injection). Real 95s run exercised normal scheduling/ack path with 6 successful heartbeat/ack exchanges over 4x the original 60s timeout margin.

### CI
- `53098148348` Build Phase 7.5 IE Integration (compile/unit tests), head `8ce2418` — **SUCCESS** (Phase75 x64 PASS, Phase75 x86 PASS). Includes new `Phase75IpcHeartbeatTests` (90s real idle) plus existing protocol/named-pipe/auth/navigation/BHO tests.
- `53098148381` Build Phase 7.5.3C CEF Host Runtime, head `8ce2418` — **SUCCESS** (x64+x86). Blocker B unaffected.
- `53098148343` Build Phase 7.5.3I ATL IE Integration (no registry writes), head `8ce2418` — **SUCCESS**.

### Blocker C verdict
**RESOLVED**.

Justification: heartbeat protocol verified; real authenticated named-pipe IPC connection survived 95.4s/95.6s idle (>60s original timeout) on x64 and x86 with same session ID, exactly 1 SESSION_OPENED, 0 disconnects, 0 expired rejections, and 6/6/6 heartbeat-ack exchanges; intentional reconnect produced a new session ID after old-session cleanup and left one active session; invalid/malformed/duplicate/wrong-session/terminated-session heartbeat cases rejected; x64/x86 CI green; auth/HMAC/session-ownership/timeout validation unchanged (no timeout relaxation). Evidence limit: long-run stability proven by real in-process named-pipe integration test, not a separate agent.exe+host.exe 24h run.

### Overall preflight verdict (updated)
- Blocker A — LCIE/content HWND/PID binding: `CODE-FIXED / CI-GREEN / RUNTIME-UNPROVEN` (unchanged).
- Blocker B — LPAC artifact permissions: `RESOLVED`.
- Blocker C — IPC heartbeat/session stability: `RESOLVED` (real 90s named-pipe x64+x86 evidence).

**Not Level 3 ready.** Blocker A still requires genuine IE LCIE runtime verification with direct visual/screenshot + HWND/PID + input/focus/resize/shutdown evidence. Level 3 embedding remains NOT PROVEN. No Level 3 visual experiment dispatched.

---

## 19. Final Level 3 runtime experiment preparation (2027-01-01, no runtime experiment)

### Baseline / scope
- Starting HEAD: `7f28a18` (`phase75-ie-integration`, clean tracked state).
- Preparation commit: `b379366` (`fix(phase75c): strengthen LCIE frame/content binding validation`) pushed to `phase75-ie-integration`.
- **No Level 3 visual runtime experiment dispatched.** `.github/workflows/test-phase753i96-level3-genuine-ie-cef-visual.yml` was not run. No genuine IE + Integration Agent + embedded CEF host controlled visual attempt was launched. No previous authorization reused.
- `IE-Reborn/Original/` untouched.

### Files inspected
- `Development/Phase753I95/src/RebornIeIntegrationAgentI95.cpp` (LCIE content HWND selection, genuine IE verification, bind payload)
- `Development/Phase75C/src/runtime/EmbeddedWindowBinding.h` (host-side HWND/PID/process validation)
- `Development/Phase75C/src/runtime/RebornCefHostRuntime.cpp` / `.h` (bind parsing, bind storage, embed/revalidation)
- `Development/Phase75C/tests/window_binding_tests.cpp`
- `Development/Phase753I96/scripts/Run-Level3VisualExperiment.ps1`
- `.github/workflows/test-phase753i96-level3-genuine-ie-cef-visual.yml`
- `Development/Phase753I96/reports/LEVEL3_GENUINE_IE_CEF_VISUAL_INTEGRATION_REPORT.md`

### LCIE frame/content association findings
- Agent already selects content HWND via `Shell DocObject View` (parent of `Internet Explorer_Server`) with fallback chain; logs window hierarchy; verifies genuine IE frame (canonical path + native x64 + PE x64 + Microsoft Authenticode + HWND/PID) and verifies content process when LCIE PID differs.
- Previous bind payload carried `content_hwnd`, content owner PID (`ie_pid`), and `frame_pid` but not frame HWND; host validated only content HWND owner PID + process image name.
- This was sufficient to fix the original LCIE PID mismatch rejection but left host-side frame/content relationship under-specified.

### Host-side validation changes (backward compatible)
- Agent bind payload now includes `frame_hwnd` in addition to `content_hwnd`, content owner PID (`ie_pid`), and `frame_pid`.
- Host parses new payload (`content_hwnd;ie_pid;frame_pid;frame_hwnd`) and legacy payload (`content_hwnd;ie_pid`).
- `EmbeddedWindowBinding` now optionally validates frame association when frame evidence is present: frame HWND exists, frame PID matches frame HWND owner, frame owner process image is `iexplore.exe` (same required-name policy), content root == frame root (`GetAncestor(...,GA_ROOT)`), and content HWND is frame root or a descendant (`IsChild`). This accepts LCIE frame/content PID separation while requiring same top-level IE frame hierarchy.
- Host stores frame HWND/PID in binding and revalidates with frame evidence before embedded browser creation. Legacy payloads still validate content HWND+PID+process name as before.

### Regression tests added/updated (Phase75C window binding)
Added real Win32 window-hierarchy cases:
- valid content child inside frame root (same-process association accepted; frame pid reported)
- stale frame/content association rejected after destroy
- missing frame HWND rejected
- missing frame PID rejected
- frame PID mismatch rejected
- frame owner process name mismatch rejected
- unrelated top-level windows rejected (`frame_content_root_mismatch` / hierarchy rejection)
- destroyed frame HWND rejected

Existing cases retained: valid hwnd+pid, null, pid mismatch, missing pid, destroyed hwnd, bogus handle, TOCTOU destroy/revalidate, owner pid reported, wrong process name rejected, empty process-name test mode.

### Runtime evidence / harness improvements
`Run-Level3VisualExperiment.ps1`:
- Keeps genuine-IE launch + hierarchy + bind + load + screenshots + window dumps flow.
- Adds `bind_rejected` / `bind_accepted` distinction, restored screenshot check, and structured category verdicts (`PASS`/`FAIL`/`INCONCLUSIVE`) for genuine IE, LCIE binding, binding validation, CEF creation, visual embedding, navigation, interaction, focus, resize, sandbox, IPC, shutdown.
- Defaults visual embedding/interaction/focus/resize to `INCONCLUSIVE` unless direct evidence is reviewed (no auto-PASS from screenshots alone).
- Records cleanup/shutdown status and an explicit manual-review note.

Still required for a future authorized run (not executed): actual CEF child HWND/parent-child proof correlated to screenshots, genuine user interaction evidence (pointer/keyboard/focus), measured resize geometry before/after maximize/restore, and full shutdown/process lifecycle proof from the run artifact.

### CI
- `53108156114` Build Phase 7.5.3C CEF Host Runtime, head `b379366` — **SUCCESS** (x64 PASS, x86 PASS). Includes window-binding tests, navigation bridge tests, subprocess/real-child dispatch, runtime regression, authenticated IPC smoke (sandbox ON).
- `53108156159` Test Phase75C LPAC artifact-transfer (Blocker B verification), head `b379366` — **SUCCESS** (x64/x86 build+stage+download+restore+smoke). Blocker B remains intact.

Evidence limit: I95 agent binary was not rebuilt by these CI workflows (Level 3 workflow is manual-dispatch only and was not dispatched). Host-side validator/runtime changes are CI-built/tested in Phase75C x64/x86.

### Remaining uncertainties
- Genuine IE LCIE runtime binding still not proven on a real IE run (Blocker A remains runtime-unproven).
- Host does not independently perform full Authenticode verification of content/frame processes (agent does; host does process image name + HWND/PID/frame-hierarchy checks).
- Frame/content relationship check is top-level-root/hierarchy based; not a full MSAA/UIA/COM object identity proof.
- No new visual embedding evidence; Level 3 still NOT PROVEN.

### Preparation verdict
**READY FOR AUTHORIZATION TO RUN A SINGLE CONTROLLED LEVEL 3 VISUAL RUNTIME EXPERIMENT** (code/harness/CI prepared), with explicit remaining runtime unknowns (genuine LCIE binding, actual CEF-in-IE visual embedding, real interaction/focus/resize/shutdown proof). No experiment dispatched.

### Blocker status (unchanged)
- Blocker A: `CODE-FIXED / CI-GREEN / RUNTIME-UNPROVEN`.
- Blocker B: `RESOLVED`.
- Blocker C: `RESOLVED`.
- Level 3 visual embedding: **NOT PROVEN**.

---

## 20. Authorized Level 3 controlled runtime experiment attempt (2027-01-01) — NOT PASS

### Authorization
- User provided fresh explicit authorization in-chat: `YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT`.
- Used for the controlled Level 3 workflow only. No previous authorization reused.

### Runs
1. **53109619687** (head `bc6d916`, workflow `Test Phase 7.5.3I.9.6 Level 3 - genuine IE + CEF visual integration (manual, gated)`) — **FAILURE**.
   - Build job failed: I95 agent compile error (`GetProcessImagePath`/`VerifyGenuineIeProcess` wrong signatures in LCIE content-process verification). Experiment job skipped. No runtime experiment executed.
   - Fix: `c09d4e6`.

2. **53110308108** (head `c09d4e6`) — **FAILURE**.
   - Build x64 CEF host + agent: **SUCCESS**.
   - Scoped genuine IE -> embedded CEF visual experiment: **FAILURE** (script error before evidence summary/screenshots).
   - Cause: harness bug in `Run-Level3VisualExperiment.ps1` used undefined `$agentRunLog` (`The variable '$agentRunLog' cannot be retrieved because it has not been set`). Also session-ready wait used `agent.log` instead of `agent-run.log`.
   - Harness fix committed: `781ebcf` (no workflow rerun dispatched).

### Direct evidence (run 53110308108 artifact `level3-genuine-ie-cef-visual-evidence`)
- Host: `HOST_READY ... sandbox=1 ipc=1 embedded=1` (pid 1340). `SESSION_OPENED` for agent client pid 1480 (`RebornIeIntegrationAgentI95.exe`) session `6296880190329489005`.
- Agent: connected/heartbeat/session ready in `agent-run.log`; `SHELLWINDOWS_COUNT count=0` across all scans (no IE window discovered by agent); no `GENUINE_IE_VERIFIED`, no `IE_WINDOW_HIERARCHY`, no `BrowserInstanceBind`, no bind accepted/rejected evidence.
- CEF/embedding: no `BROWSER_BINDING*`, no `EMBEDDED_BROWSER_WINDOW*`, no `CEF_DISPATCH`, no `OnLoadEnd`.
- Navigation/served: no `level2-loopback-served.log`; no loopback served evidence. Timeline shows navigate sent to ShellWindow but no follow-up evidence captured.
- Screenshots/window dumps/summary: **missing** (script crashed before capture).
- Sandbox: host reported `sandbox=1`.

### Verdict
**LEVEL 3 FAIL / NOT PROVEN (no visual embedding evidence).**

- Genuine IE observable by agent: **FAIL/UNPROVEN** (agent saw no ShellWindows IE instance).
- LCIE binding: **NOT PROVEN** (no bind).
- Binding validation: **NOT PROVEN**.
- CEF creation: **NOT PROVEN**.
- Visual embedding: **NOT PROVEN** (no screenshots, no HWND parent/child proof).
- Navigation: **NOT PROVEN**.
- Interaction/focus/resize: **NOT PROVEN**.
- Sandbox: **PASS (host startup evidence only)**.
- IPC session open: **PASS (session opened)**.
- Shutdown/cleanup evidence: **INCOMPLETE** (harness crashed).

### Blocker status
- Blocker A (LCIE PID mismatch): CODE-FIXED / CI-GREEN / **RUNTIME-UNPROVEN**.
- Blocker B (artifact LPAC ACE loss): **RESOLVED**.
- Blocker C (session idle timeout / heartbeat): **RESOLVED** (startup/session evidence only in this failed run).
- Harness issue (new, test-only): undefined `$agentRunLog` crashed run 53110308108 before evidence collection — fixed in `781ebcf`, not rerun.

### Next step (requires fresh explicit authorization)
Fixing the harness bug is not a Level 3 proof. A new controlled run requires a fresh explicit `YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT` authorization after reviewing this report.

---

## 21. Authorized Level 3 controlled runtime experiment (2027-01-01) — FAIL / NOT PROVEN

### Authorization
- User provided fresh explicit authorization: `YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT`.
- Single controlled run dispatched: **53121655497** (head `818d578`, workflow `Test Phase 7.5.3I.9.6 Level 3 - genuine IE + CEF visual integration (manual, gated)`, ref `phase75-ie-integration`).
- URL: https://github.com/Playerz-4/ie-reborn/actions/runs/53121655497
- Workflow result: build SUCCESS, experiment job SUCCESS (script completed) — **workflow success is not Level 3 PASS**.

### Direct artifact evidence (`level3-genuine-ie-cef-visual-evidence`)
- Host: `HOST_READY ... sandbox=1 ipc=1 embedded=1` (pid 7560). `SESSION_OPENED` for agent pid 5888, session `5876043148623606636`.
- Agent: genuine IE frame discovered/verified: HWND `131502` (0x201AE, `IEFrame`), PID `4484`, exe `C:\Program Files\Internet Explorer\iexplore.exe`, x64, Microsoft Authenticode, `checks=canonical_path,native_x64,pe_x64,authenticode_microsoft,hwnd_pid`.
- Window hierarchy: `IE_WINDOW_HIERARCHY ie_hwnd=131502 ie_pid=4484 content_hwnd=131804 reason=selected=Shell DocObject View(parent of Internet Explorer_Server)`.
- LCIE observation (real): content HWND `0x202DC` (`Shell DocObject View`) owner PID `6916` (`Internet Explorer_Server` child same PID) is a different process than frame PID 4484. Content process image: `C:\Program Files (x86)\Internet Explorer\iexplore.exe` (x86 LCIE content process).
- Binding decision: agent logged `CONTENT_PROCESS_NOT_VERIFIED frame_pid=4484 content_pid=6916 reason=process_image_mismatch:C:\Program Files (x86)\Internet Explorer\iexplore.exe` for BeforeNavigate2/NavigateComplete2/DocumentComplete. **No `BrowserInstanceBind` sent** (`bind_sent=False`).
- Host: received `REQUEST_VALIDATION` for `http://127.0.0.1:31337/phase753-level2/l3-visual-20261230` (external_browser_id=131502, ticket=1, url_valid=1, session_ownership=verified, duplicate=0). No `BROWSER_BINDING*`, no `NAVIGATION_DISPATCH*`, no `EMBEDDED_BROWSER_WINDOW*`, no `CEF_DISPATCH`, no `OnLoadEnd`.
- Loopback: served `GET /phase753-level2/l3-visual-20261230` status 200 (request_count=1). This confirms IE navigated in its own engine; CEF did not render.
- Screenshots/window dumps: present (normal/maximized/restored + windows-before-resize/maximized). Window dumps show IE frame/content hierarchy with `Shell DocObject View`/`Internet Explorer_Server` (pid 6916) inside IEFrame (pid 4484); no CEF child window evidence.
- Summary verdict from harness: `OVERALL=LEVEL 3 FAIL` (genuine_ie=PASS, lcie_binding=FAIL, cef_creation=INCONCLUSIVE, visual_embedding=INCONCLUSIVE, navigation=FAIL, sandbox=PASS, ipc=PASS).

### Root cause (new runtime blocker, honest)
Agent reuses `VerifyGenuineIeTarget()` for LCIE content-process verification. That function requires canonical x64 IE path (`Program Files\Internet Explorer\iexplore.exe`) and x64 PE/Auth checks; it rejects genuine LCIE x86 content process `C:\Program Files (x86)\Internet Explorer\iexplore.exe` as `process_image_mismatch`. This prevents binding in real LCIE mode.

This is a **real runtime-discovered blocker** (not a PASS). It is stricter than needed for genuine signed x86 LCIE content processes.

### Verdict
**LEVEL 3 FAIL / NOT PROVEN.**
- Genuine IE: PASS (frame verified).
- LCIE content association/binding: FAIL (genuine x86 LCIE content process rejected by agent verifier; no bind sent).
- CEF creation/embedding: NOT PROVEN.
- Visual embedding: NOT PROVEN.
- Navigation via CEF: NOT PROVEN (IE served page in its own engine; no CEF dispatch).
- Interaction/focus/resize: NOT PROVEN.
- Sandbox: PASS (startup evidence).
- IPC: PASS.

### Blocker status
- Blocker A (LCIE PID mismatch): CODE-FIXED for PID mismatch transport/host validation, but **runtime still blocked** by agent-side x64-only content-process verifier rejecting genuine x86 LCIE `iexplore.exe`.
- Blocker B: RESOLVED.
- Blocker C: RESOLVED.
- Level 3 visual embedding: **NOT PROVEN**.

### Required next fix (no runtime run dispatched)
Adjust agent content-process verification to accept genuine Microsoft-signed `iexplore.exe` content processes in both canonical IE locations/architectures as appropriate for LCIE (x86 content under x64 frame), while preserving Authenticode/Microsoft signer/path legitimacy/identity checks. Then rerun CI; Level 3 runtime rerun requires fresh explicit authorization.

---

## 22. Mixed-architecture LCIE content-process verification fix (2027-01-01, no runtime experiment)

### Baseline
- Starting HEAD: `2f75202` (`phase75-ie-integration`).
- Fix commits: `3f9d67c` (code+tests+CI wiring), `6137062` (test suffix fix), `906d1cb` (test WOW64 PE assertion fix), `91ea151` (test effective-machine assertion fix).
- Final HEAD: see section 22 commit / final response.
- **No Level 3 visual runtime experiment dispatched.** `.github/workflows/test-phase753i96-level3-genuine-ie-cef-visual.yml` was not run. No genuine IE + Integration Agent + embedded CEF host launch. No previous authorization reused.

### Historical failure (from section 21 / run 53121655497)
- Genuine x64 IE frame verified: HWND `131502` / PID `4484` / `C:\Program Files\Internet Explorer\iexplore.exe` / x64 / Microsoft Authenticode.
- Genuine LCIE content process (same frame hierarchy): content HWND `131804` (`0x202DC`, Shell DocObject View / Internet Explorer_Server), PID `6916`, `C:\Program Files (x86)\Internet Explorer\iexplore.exe` (x86 WOW64 LCIE content).
- Agent rejected content process with `CONTENT_PROCESS_NOT_VERIFIED ... reason=process_image_mismatch:C:\Program Files (x86)\Internet Explorer\iexplore.exe` because it reused `VerifyGenuineIeTarget()` (x64-frame-only verifier: canonical x64 path + native x64 process + x64 PE required).
- Result: no `BrowserInstanceBind` sent, no CEF browser created, no CEF navigation/embedding; IE/Trident served the loopback page. Level 3 NOT PROVEN.

### Implementation (architecture-aware, security-preserving)
- Preserved `VerifyGenuineIeTarget()` unchanged for strict genuine x64 IE frame verification (canonical path, native x64, x64 PE, Microsoft Authenticode, HWND/PID checks).
- Added `VerifyGenuineIeContentProcess()` (agent-side) for LCIE content-process verification:
  - requires valid content HWND and owner PID match (`GetWindowThreadProcessId`).
  - verifies frame/content relationship when frame evidence provided: frame HWND/PID valid, `GA_ROOT` match, content is frame root or descendant.
  - opens actual owner process (`PROCESS_QUERY_LIMITED_INFORMATION`), reads actual image path (`QueryFullProcessImageNameW`), canonicalizes (`GetFinalPathNameByHandleW`).
  - determines actual process architecture via `IsWow64Process2` (no assumption from frame/agent/host/name); unsupported/unknown arch => reject (`CONTENT_PROCESS_ARCH_DETECTION_FAILED` / `CONTENT_PROCESS_ARCH_UNSUPPORTED`).
  - selects trusted expected IE path by effective process machine: x64 => `\Program Files\Internet Explorer\iexplore.exe`; x86 on x64 host => `\Program Files (x86)\Internet Explorer\iexplore.exe`; x86 on x86 host => `\Program Files\Internet Explorer\iexplore.exe`. Canonical exact-path comparison; arbitrary `iexplore.exe` names/dirs rejected.
  - validates PE machine from actual file and requires PE machine == effective process machine (`CONTENT_PROCESS_PE_ARCH_MISMATCH` / `CONTENT_PROCESS_PE_INVALID`).
  - verifies Microsoft Authenticode on canonical content executable (`CONTENT_PROCESS_SIGNATURE_INVALID` on failure) using existing WinVerifyTrust/cert-chain/signer checks; no filename/publisher-string-only trust.
  - TOCTOU/liveness: rechecks process exit code and HWND owner PID after verification (`CONTENT_PROCESS_EXITED`, `CONTENT_HWND_OWNER_PID_MISMATCH`).
  - emits structured diagnostics (`frame_hwnd/pid`, `content_hwnd/pid`, `content_arch`, canonical path, signer) on accept; explicit reason codes on reject.
- Agent event path now uses content verifier for LCIE content PID != frame PID; bind is withheld when verification fails. Same-PID case logs explicit same-as-frame association.
- Host-side `EmbeddedWindowBinding` unchanged except prior section-19 hardening already present: HWND existence, actual owner PID retrieval/match, process image name `iexplore.exe`, frame/content root+descendant relationship when frame evidence supplied, TOCTOU revalidation before embed, no agent-PID trust. Host does **not** perform Authenticode verification (not claimed).

### Tests
- New Phase753I95 pure/Win32 classification test: `Development/Phase753I95/src/ie_content_process_verification_tests.cpp` + `IeContentProcessVerification.h` (CMake target `Phase753I95IeContentProcessVerificationTests`).
  - x64 expected path classification.
  - x86 expected path classification (Program Files (x86) on x64 host).
  - unsupported arch rejected.
  - untrusted path / wrong-dir same filename rejected.
  - missing path rejected.
  - canonical genuine x86/x64 IE path accepted when present on runner (skip if not present).
  - PE machine read for known system binary.
  - real cross-bitness process inspection: x64 test spawns WOW64 x86 `SysWOW64\cmd.exe`, verifies arch detected as x86/WOW64, path query + canonicalization, PE machine x86.
  - missing PE file rejected.
- Existing host window-binding tests remain (null/pid mismatch/missing pid/destroyed/bogus/TOCTOU/owner PID/wrong process name/empty-name test mode/frame-content hierarchy/stale frame/frame PID mismatch/frame name mismatch). Built/run by Phase75C workflow.
- Existing Phase75 IPC auth/navigation/external-agent regression tests and heartbeat tests remain in CI workflows.

### CI (no Level 3 workflow dispatched)
- `53124296400` **Build Phase 7.5.3C CEF Host Runtime** (head `3f9d67c`) — **SUCCESS** (x64+x86). Includes Phase75C window binding tests, navigation bridge tests, IPC smoke tests, runtime/subprocess tests, sandbox checks.
- `53125062550` Phase 7.5.3I.9.5 Authenticated IPC Integration (gated), authorization=NO (head `6137062`) — **FAILURE** due to brittle test assertion (`cmd.exe PE machine matches native machine` under WOW64); fixed by `906d1cb`/`91ea151`.
- `53125539380` Phase 7.5.3I.9.5 Authenticated IPC Integration (gated), authorization=NO (head `906d1cb`) — **FAILURE** due same assertion on x86/WOW64 path semantics; fixed by `91ea151`.
- `53125959962` **Phase 7.5.3I.9.5 Authenticated IPC Integration (gated)**, authorization=NO (head `91ea151`) — **SUCCESS**. x64+x86 build + Phase75 IPC auth/navigation/external-agent regression tests + `Phase753I95IeContentProcessVerificationTests` PASS.
- `53124304263` Build Phase 7.5 IE Integration (compile/unit tests) (head `3f9d67c`) — **FAILURE** in unrelated Phase75 IPC navigation test (`TestServerShutdownDisconnectAndTimeout`), not caused by this change; the same IPC test suite passed in `53125959962`.

### Limitations / not proven
- No genuine Microsoft-signed x86 `iexplore.exe` content-process Authenticode path was exercised in CI (unit tests cover classification/arch/PE/path/cross-bitness inspection; Authenticode requires real signed IE binary on Windows).
- Agent x64/x86 build was exercised by I95 workflow; runtime agent was not launched against genuine IE.
- No genuine IE Level 3 runtime rerun performed; no CEF-inside-IE visual evidence.

### Verdict
**LCIE VERIFICATION FIXED — RUNTIME UNPROVEN**

Blockers: A = code-fixed for mixed-arch LCIE verification, CI-green, runtime-unproven; B = RESOLVED; C = RESOLVED. Level 3 visual embedding remains NOT PROVEN.

---

## 23. Controlled Level 3 genuine IE + CEF visual runtime experiment (2027-01-01) — NOT PROVEN (major progress)

### Authorization / run
- Fresh explicit authorization supplied in current task: `YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT` (single controlled run only; no previous authorization reused).
- Workflow: `Test Phase 7.5.3I.9.6 Level 3 - genuine IE + CEF visual integration (manual, gated)` (`.github/workflows/test-phase753i96-level3-genuine-ie-cef-visual.yml`).
- Run: **53130470671** — https://github.com/Playerz-4/ie-reborn/actions/runs/53130470671
- Head/branch: `9e3d9a296988ced96447cadcf9cd14c35e6c72bd` / `phase75-ie-integration`.
- Workflow conclusion: SUCCESS (build + experiment jobs). Workflow success is not Level 3 PASS.

### Preflight (confirmed before dispatch)
- `VerifyGenuineIeTarget()` strict frame verifier present/unchanged; `VerifyGenuineIeContentProcess()` present.
- `IsWow64Process2` used; unknown/unsupported arch rejected; canonical arch-specific IE paths enforced; PE machine must match effective process arch; Microsoft Authenticode mandatory.
- HWND owner PID, frame/content hierarchy, process liveness/HWND ownership revalidation present.
- Host `EmbeddedWindowBinding` independent validation present (HWND/PID/process name/frame hierarchy/TOCTOU). No host Authenticode claim.
- CEF sandbox enabled (`sandbox=1`), authenticated named-pipe IPC enabled, LPAC ACL helper applied (`apply_lpac_acl=ok`), heartbeat code unchanged.

### Genuine frame / LCIE content process evidence (agent-run.log)
- Genuine IE frame: HWND `66194` (0x10292), PID `2476`, exe `C:\Program Files\Internet Explorer\iexplore.exe`, arch x64, signer `Microsoft Corporation`, `GENUINE_IE_VERIFIED ... checks=canonical_path,native_x64,pe_x64,authenticode_microsoft,hwnd_pid`.
- Content HWND selected: `66304` (0x10300) reason `selected=Shell DocObject View(parent of Internet Explorer_Server)`.
- LCIE content process (verified by new mixed-arch verifier): `frame_hwnd=66194 frame_pid=2476 content_hwnd=66304 content_pid=2288 content_arch=x86 exe="C:\Program Files (x86)\Internet Explorer\iexplore.exe" signer="Microsoft Corporation"` (`GENUINE_IE_CONTENT_PROCESS_VERIFIED`). Same verification repeated on NavigateComplete2/DocumentComplete/OnQuit.
- This is the exact failing case from run 53121655497 (x64 frame + x86 LCIE content process) and is now accepted.

### IPC / binding / CEF evidence (host.log)
- `HOST_READY ... sandbox=1 ipc=1 embedded=1` (pid 5176).
- `SESSION_OPENED ... session_id=3492207939143957065 client_pid=2872 ... RebornIeIntegrationAgentI95.exe`.
- Agent sent `BrowserInstanceBind browser=66194 content_hwnd=66304 content_pid=2288 frame_pid=2476 frame_hwnd=66194` then `NavigationRequest ... ticket=1 url=http://127.0.0.1:31337/phase753-level2/l3-visual-20261230`.
- Host: `BROWSER_BINDING ... content_hwnd=66304 ie_pid=2288 frame_pid=2476 frame_hwnd=66194 validated=1 lcie_association=frame_validated`.
- Host: `REQUEST_VALIDATION ... url_valid=1 session_ownership=verified duplicate=0` -> `EMBEDDED_BROWSER_WINDOW_PENDING ... expected_parent=66304` -> `BROWSER_MAPPING ... created_new=1` -> `TICKET_OWNERSHIP_COMMIT` -> `NAVIGATION_ACCEPTED`.
- CEF: `OnAfterCreated manager_instance_id=1 cef_browser_id=1`; `CEF_DISPATCH ... path=queued_after_async_create`; `OnBeforeBrowse`/`OnLoadStart`/`OnLoadEnd`/`OnTitleChange` for the controlled URL.
- CEF load proof: `OnTitleChange ... title=IE Reborn Level 3 Visual Test`; `OnLoadEnd ... url=http://127.0.0.1:31337/phase753-level2/l3-visual-20261230 http_status=200`; `OnLoadingStateChange ... is_loading=0`.
- CEF closed: `OnBeforeClose ... cef_browser_id=1` during cleanup.

### HWND / embedding / resize evidence (window dumps)
- Before resize: `Shell DocObject View` HWND `0x10300` (66304, PID 2288) visible, client 784x514, child of IE frame hierarchy. Inside it: `Chrome_WidgetWin_1` HWND `0x40350` (PID 5176, CEF host process) visible 784x514, child of 0x10300; `Chrome_RenderWidgetHostHWND` HWND `0x10354` (PID 5176) visible 784x514, child of Chrome widget. `Internet Explorer_Server` HWND `0x50334` (PID 2288) also visible in same Shell DocObject View.
- Maximized: same CEF child chain resized to client 1024x650 (`Shell DocObject View`, `Chrome_WidgetWin_1`, `Chrome_RenderWidgetHostHWND` all 1024x650). This is objective parent-child/resize evidence for the embedded CEF window.
- No visible top-level CEF browser window used for content; top-level `Chrome_WidgetWin_0` windows observed were invisible/0x0.

### Navigation / endpoint evidence
- Loopback served 200 for `http://127.0.0.1:31337/phase753-level2/l3-visual-20261230` (two requests logged; second consistent with normal browser fetch/follow-up within controlled origin).
- CEF OnLoadEnd http_status=200 and title prove Chromium loaded the controlled page (not merely HTTP served).

### Visual / interaction / focus / shutdown evidence
- Screenshots captured: `screenshot-normal.png`, `screenshot-maximized.png`, `screenshot-restored.png` (artifacts present). I cannot visually inspect image contents in this environment; screenshots must be treated as artifact evidence requiring human review for "visibly renders inside IE content area".
- Mouse interaction: no automated click/input result captured. NOT PROVEN.
- Keyboard interaction/focus: no automated keyboard/focus transition evidence captured. NOT PROVEN.
- Resize: objective HWND geometry resize evidence present (CEF child chain 784x514 -> 1024x650 on maximize). Restore screenshot exists but no separate restored window dump.
- Shutdown: CEF `OnBeforeClose` observed; timeline shows `cleanup_done shutdown_clean=False` (harness cleanup ended with forced-kill/unclean flag). Shutdown not fully clean.

### Verdict (strict)
**LEVEL 3 NOT PROVEN** (major integration progress; not PASS).

- Genuine IE frame: PASS.
- LCIE content (genuine x86, mixed arch): PASS.
- Architecture detection: PASS.
- HWND hierarchy / binding validation: PASS.
- Authenticated BrowserInstanceBind accepted: PASS.
- CEF creation (embedded): PASS.
- CEF navigation/load to controlled page (Chromium): PASS.
- Visible rendering inside IE content area: **NOT PROVEN** (CEF child HWND in bound content HWND + CEF 200/title evidence strong; screenshot visual confirmation not machine-verified here).
- Trident exclusion: **STRONG but not formally screenshot-proven** (CEF child HWND loaded URL/title 200; IE_Server also present in same container).
- Mouse interaction: **NOT PROVEN**.
- Keyboard interaction/focus: **NOT PROVEN**.
- Resize: **PARTIAL PASS / evidence present** (CEF child resized with content area on maximize; restore not dump-proven).
- Sandbox: PASS.
- IPC: PASS.
- Shutdown: **NOT CLEANLY PROVEN** (`OnBeforeClose` seen; harness reported shutdown_clean=False).

### Why not PASS
PASS requires all critical Level 3 requirements to have objective evidence. Missing/not fully objective: visual screenshot confirmation reviewed as showing Chromium page inside IE content area, mouse interaction, keyboard/focus, and clean shutdown. Also IE_Server remained visible in the same Shell DocObject View alongside the CEF child; z-order/visual dominance is not proven by dumps alone.

### Blocker status after run
- Mixed-arch LCIE content verification (old blocker from 53121655497): **RESOLVED in runtime evidence** (genuine x86 LCIE content process accepted, bind sent/accepted).
- Blocker B: RESOLVED.
- Blocker C: RESOLVED.
- Level 3: **NOT PROVEN** (not FAIL on integration path; remaining evidence gaps are visual/interaction/focus/clean-shutdown proof).

---

## 24. Level 3 verification-gap closure pass (2027-01-01, no runtime experiment)

### Baseline
- Starting HEAD: `6002f7f` (section 23, run 53130470671, verdict `LEVEL 3 NOT PROVEN`).
- Changes commit: `c35a8cf` (`fix(phase75): improve embedded CEF z-order and graceful host shutdown`).
- **No Level 3 runtime experiment dispatched.** `test-phase753i96-level3-genuine-ie-cef-visual.yml` not run. No genuine IE + Integration Agent + embedded CEF host launched.

### Window hierarchy / z-order findings (from run 53130470671 artifacts)
- Bound content container: `Shell DocObject View` HWND `0x10300` (PID 2288, LCIE x86 content process), child of `TabWindowClass` 0x102F8.
- Children (EnumChildWindows dump order, topmost-first among siblings): `Chrome_WidgetWin_1` 0x40350 (PID 5176, CEF host) -> `Chrome_RenderWidgetHostHWND` 0x10354 (PID 5176, child of 0x40350) -> `Internet Explorer_Server` 0x50334 (PID 2288). Both direct siblings of 0x10300 (`Chrome_WidgetWin_1` and `Internet Explorer_Server`) were visible and same bounds (784x514 normal, 1024x650 maximized).
- Finding: CEF child was already ahead of `Internet Explorer_Server` in EnumChildWindows/z-order at capture time. This supports (but does not by itself screenshot-prove) CEF visual dominance. The remaining risk is that screenshots/human review were not captured as explicit visual-confirmation evidence.

### Code changes
- `Development/Phase73E/src/browser/CefBrowserClient.cpp`: on `OnAfterCreated`, bring CEF browser HWND to top of sibling z-order (`SetWindowPos(HWND_TOP, SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW)`) inside the IE content container. No Trident window hide/destroy; defensive only.
- `Development/Phase75C/src/host/Phase75CHostMain.cpp`: added `--shutdown-event <name>`; embedded host waits for named event, then exits message loop and runs normal `runtime.Shutdown()` path (no forced termination as clean proof).

### Harness / diagnostics improvements
- `Development/Phase753I96/scripts/Run-Level3VisualExperiment.ps1`:
  - starts host with per-run shutdown event; on cleanup signals event and waits for host exit (graceful) before fallback kill.
  - records `ie_graceful`, `host_graceful`, `agent_exited`, `shutdown_clean`.
  - captures `windows-restored.txt` in addition to normal/maximized dumps.
  - records `host_onbeforeclose_seen` and `windows_restored_dump` checks.
- Visual proof procedure prepared (not executed): use existing screenshots + normal/maximized/restored window dumps to confirm CEF child parent=z-bound content HWND, bounds match, and CEF above IE_Server sibling; manual human review of screenshots required for actual painted content.

### Shutdown investigation
- Run 53130470671: CEF `OnBeforeClose` observed (`cef_browser_id=1`) at 11:19:21.743Z; harness cleanup began 11:19:21.647Z and ended 11:19:25.663Z with `shutdown_clean=False`.
- Root cause: embedded host has no Win32 main window; harness called `CloseMainWindow()` (ineffective) and force-killed host after timeout. This is a harness/host-shutdown signaling gap, not evidence of CEF browser-close failure. Browser close callback (`OnBeforeClose`) was observed.
- Fix: explicit shutdown event for graceful host exit. Runtime shutdown path already performs browser close/CEF shutdown.

### Mouse / keyboard / focus / resize status
- Mouse/keyboard/focus: **not automated in CI/runtime harness** in this pass. Existing controlled test page contains identifiable interactive elements; harness still lacks deterministic automated input injection + result capture. Remains runtime-evidence gap.
- Resize: objective evidence already exists from run 53130470671 (CEF child chain 784x514 normal -> 1024x650 maximized). Harness now also captures restored dump. Still needs runtime confirmation after code changes.

### Regression / CI
- `53133258753` **Build Phase 7.5.3C CEF Host Runtime** (head `c35a8cf`) — **SUCCESS** (x64+x86). Confirms host/main + Phase73E/Phase75C compile and existing window-binding/runtime tests pass after z-order and shutdown-event changes.
- Existing I95 mixed-arch verification CI remains green on `91ea151` (`53125959962`, x64+x86). No I95 code changed in this pass.

### Remaining limitations (runtime proof required)
- Human-reviewed screenshot confirmation that Chromium content is visibly painted over/inside IE content area (not just child HWND present).
- Automated/deterministic mouse click and keyboard/focus evidence delivered to embedded CEF page.
- Clean graceful shutdown proof with new shutdown-event path in a real run (`host_graceful=true`, CEF close + host exit + agent exit).
- Confirmation IE_Server does not visually dominate despite z-order/bounds.

### Readiness
**READY FOR FINAL LEVEL 3 RUNTIME VERIFICATION** (engineering/instrumentation complete for known z-order + shutdown gaps; visual/interaction/focus/clean-shutdown still require the authorized runtime experiment). Actual Level 3 verdict remains **LEVEL 3 NOT PROVEN** until that run proves all required behavior.

---

## 25. Final authorized Level 3 runtime verification attempt (2027-01-01) — NOT PROVEN (harness script error, no experiment)

### Authorization / run
- Fresh explicit authorization supplied in current task: `YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT` (single controlled run only; no previous authorization reused).
- Run: **53135071974** — https://github.com/Playerz-4/ie-reborn/actions/runs/53135071974
- Head/branch: `26b6e492ba5c9692414cfa44d91c411508184217` / `phase75-ie-integration`.
- Build job: SUCCESS. Experiment job: FAILURE before experiment started.

### Failure
- `Run-Level3VisualExperiment.ps1` crashed at line 104: `The variable '$PID_' cannot be retrieved because it has not been set.`
- Cause: harness typo in shutdown-event name interpolation (`$PID_` parsed as variable name; should be `${PID}_`). Introduced in `c35a8cf`.
- Artifact `level3-genuine-ie-cef-visual-evidence` contains only `endpoint.err.log`, `endpoint.log`, `timeline.txt` (862 bytes total). No host/agent/browser evidence, no screenshots, no window dumps.

### Result
- No genuine IE / LCIE / bind / CEF / visual / input / shutdown evidence produced.
- **LEVEL 3 NOT PROVEN**.

### Remediation (no rerun)
- Fixed harness interpolation in `Run-Level3VisualExperiment.ps1` (`${PID}_`) after this failed run. No Level 3 workflow rerun dispatched (authorization was for one controlled run; do not retry automatically).

### Verdict
**LEVEL 3 NOT PROVEN**

---

## 26. Level 3 harness validation / preflight hardening (2027-01-01, NON-RUNTIME)

### Baseline
- Starting HEAD: `a62ebe4` (section 25; failed run 53135071974; harness PID interpolation typo fixed).
- Validation commit: `479d351` (`test(phase753i96): add harness preflight-only validation`).
- **No Level 3 runtime workflow dispatched.** **No genuine IE + Integration Agent + embedded CEF host launched together.** No runtime authorization requested/used.

### Original failure (run 53135071974)
- Harness crashed before experiment: `Run-Level3VisualExperiment.ps1:104` — `$PID_` variable undefined.
- Root cause: PowerShell variable interpolation parsed `$PID_` as a variable name (underscore is valid in PS identifiers). Fix in `a62ebe4`: `${PID}_`.

### Static inspection
- Scanned Level 3 harness scripts (`Run-Level3VisualExperiment.ps1`, `Start-Level2LoopbackEndpoint.ps1`, `Apply-CefRuntimeLpAc.ps1`) for `$[A-Za-z_][A-Za-z0-9]*_` interpolation patterns: **no remaining matches**.
- Confirmed `${PID}_` is used for shutdown-event name.

### PowerShell syntax validation (local, in-process parser)
- `Run-Level3VisualExperiment.ps1`: **PARSE PASS** (System.Management.Automation.Language.Parser, no errors)
- `Start-Level2LoopbackEndpoint.ps1`: **PARSE PASS**
- `Apply-CefRuntimeLpAc.ps1`: **PARSE PASS**
- `Test-Level3HarnessPreflight.ps1`: **PARSE PASS**

### Shutdown-event name regression (local, isolated)
- Generated names with current process PID: format `^Local\\IERebornPhase753I96HostShutdown_\d+_[a-f0-9]{32}$` **PASS**; contains `${PID}_` **PASS**; non-empty **PASS**; two generations unique **PASS**.
- No real runtime shutdown event signaled; name generation only.

### Harness preflight-only mode (code)
- Added `-PreflightOnly` switch to `Run-Level3VisualExperiment.ps1`.
- Preflight validates: TestId format, loopback URL format, HostExe/AgentExe/IeExe presence, LPAC script presence, endpoint script presence, artifact dir, shutdown-event name non-empty/PID/format.
- Writes `harness_preflight.json`; emits stage markers (`PREFLIGHT_STARTED`, `SHUTDOWN_EVENT_NAME_CREATED`, `PREFLIGHT_COMPLETED`, `ARTIFACT_DIRECTORY_READY`, `PREFLIGHT_ONLY_EXIT` / `PREFLIGHT_FAILED`).
- Preflight-only exits with `HARNESS_PREFLIGHT_OK` **before** `RUNTIME_LAUNCH_PENDING`, LPAC apply, endpoint start, host/agent/IE launch.
- Normal runtime path unchanged.

### Local execution limitation
- Actual subprocess execution of `Run-Level3VisualExperiment.ps1` is blocked on this local machine by Windows AMSI/AV (`ScriptContainedMaliciousContent`) for the harness file (contains Win32 P/Invoke Add-Type blocks). This prevented local subprocess preflight invocation tests (missing-exe fail / dummy-pass) from running here.
- The parser and event-name checks passed locally; the preflight control flow is static-reviewable (exit 0 before runtime launch).

### CI wiring
- Added non-runtime workflow: `.github/workflows/test-phase753i96-harness-validation.yml` (`Test Phase 7.5.3I.9.6 Harness Preflight Validation (no runtime)`, workflow_dispatch) running `Test-Level3HarnessPreflight.ps1`.
- Workflow dispatch from API was not accepted for this new non-default-branch workflow file at push time (GitHub 404 workflow-not-found-on-default-branch index limitation). Workflow file is present on `phase75-ie-integration` for Actions UI/manual dispatch when indexed.
- No gated Level 3 runtime workflow dispatched.

### Remaining limitations
- Preflight-only subprocess pass/fail cases not executed on a non-AMSI-blocked runner in this session (workflow wired but not dispatched).
- Full harness runtime still unproven (by design).

### Verdict
**HARNESS VALIDATION FAIL — NOT READY** (local parse/event-name/static checks pass, but required preflight-only subprocess + failure-path execution evidence was not obtained on a runnable runner in this session; workflow wired for CI execution).
Actual Level 3 verdict remains **LEVEL 3 NOT PROVEN**.

---

## 27. Harness validation PASS on GitHub-hosted Windows (2027-01-01, NON-RUNTIME)

### Baseline
- Starting HEAD for this pass: `e708f3a` (section 26; local AMSI-limited validation).
- Commits: `479d351` (preflight-only mode + validation script + workflow), `1e74a89` (workflow push trigger + hardened checks), this report commit.
- **No Level 3 runtime workflow dispatched.** **No genuine IE + Integration Agent + embedded CEF host launched together.** No runtime authorization requested/used.

### GitHub-hosted validation workflow
- Workflow: `Test Phase 7.5.3I.9.6 Harness Preflight Validation (no runtime)` (`.github/workflows/test-phase753i96-harness-validation.yml`)
- Run: **53139878546** — https://github.com/Playerz-4/ie-reborn/actions/runs/53139878546
- Head: `1e74a89fe068c3f10aada195473ac27acacc6c23` (`phase75-ie-integration`)
- Trigger: push (path-filtered; workflow_dispatch also available)
- Runner: GitHub-hosted Windows (`windows-latest`)
- Conclusion: **SUCCESS**

### Actual test results (artifact `phase753i96-harness-validation`)
- Parse (System.Management.Automation.Language.Parser): `Run-Level3VisualExperiment.ps1` PASS; `Start-Level2LoopbackEndpoint.ps1` PASS; `Apply-CefRuntimeLpAc.ps1` PASS; `Test-Level3HarnessPreflight.ps1` PASS.
- Shutdown-event name regression: format `^Local\\IERebornPhase753I96HostShutdown_\d+_[a-f0-9]{32}$` PASS, PID/underscore/non-empty/unique PASS.
- Preflight-only missing executable: FAIL as expected (exit=1), `harness_preflight.json` written, no runtime launch markers. PASS.
- Preflight-only missing helper script (harness copied without helpers): FAIL as expected (exit=1), preflight JSON written, no runtime launch. PASS.
- Preflight-only invalid artifact directory: FAIL as expected (exit=1), no runtime launch. PASS.
- Preflight-only dummy pass (valid dummy exes/scripts present): exit=0, `harness_preflight.json` ok=true/preflightOnly=true/shutdownEventNameFormat=true/shutdownEventNameHasPid=true/lpacScriptPresent=true/endpointScriptPresent=true, output contains `PREFLIGHT_ONLY_EXIT` + `HARNESS_PREFLIGHT_OK`, no `RUNTIME_LAUNCHED`/endpoint/host/agent pid markers. PASS.
- No runtime launch markers: PASS.
- OVERALL=PASS.

### Safety boundary confirmation
- Validation tests used only parser, string generation, and harness `-PreflightOnly` subprocesses with dummy/nonexistent inputs.
- No LPAC modification in preflight-only pass, no endpoint started, no Integration Agent launched, no embedded CEF host launched, no genuine IE launched.
- Gated Level 3 runtime workflow was not dispatched.

### Verdict
**HARNESS VALIDATION PASS — READY FOR FRESH AUTHORIZATION**

Actual Level 3 verdict remains **LEVEL 3 NOT PROVEN**.

---

## 28. Final authorized Level 3 runtime verification (2027-01-01) — NOT PROVEN

### Authorization / run (single run only)
- Fresh explicit authorization supplied in this task: `YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT`. No previous authorization reused. Exactly one run dispatched; no retry.
- Workflow: `Phase 7.5.3I.9.6 Level 3 genuine IE + CEF visual integration (gated)` (`test-phase753i96-level3-genuine-ie-cef-visual.yml`)
- Run: **53140517017** — https://github.com/Playerz-4/ie-reborn/actions/runs/53140517017
- Branch/head: `phase75-ie-integration` / `738fb80d5522bdf03820c8161b21dc635ab71be3`
- Jobs: build SUCCESS; scoped experiment SUCCESS (workflow success is **not** Level 3 PASS).
- Artifacts: `level3-genuine-ie-cef-visual-evidence` (206808 bytes), `phase75c-l3-x64`.

### Preflight
- Harness preflight PASS (artifact `harness_preflight.json`, `preflightOnly=false`, all checks true incl. shutdownEventNameHasPid/Format). Local in-process parse PASS for all 4 Level 3 scripts (0 errors). Harness validation CI 53139878546 (head 1e74a89, windows-latest) PASS.
- Minor harness inconsistency observed (non-fatal): preflight logged shutdown event name `..._1348_81381c...` then runtime regenerated/passed a different name `..._1348_2b5bdc...` to host; host received the runtime name and exited gracefully.

### Genuine IE frame (PASS)
- `GENUINE_IE_VERIFIED` hwnd=66158 pid=3332 arch=x64 exe=`C:\Program Files\Internet Explorer\iexplore.exe` signer="Microsoft Corporation" checks=`canonical_path,native_x64,pe_x64,authenticode_microsoft,hwnd_pid` (agent-run.log).
- `EVENT_ADVISE_SUCCESS` cookie=4 key=`punk=0x2999ef1d978;hwnd=66158;pid=3332`.

### Genuine x86 LCIE content process (PASS)
- `GENUINE_IE_CONTENT_PROCESS_VERIFIED` frame_hwnd=66158 frame_pid=3332 content_hwnd=131810 content_pid=5904 content_arch=x86 exe=`C:\Program Files (x86)\Internet Explorer\iexplore.exe` signer="Microsoft Corporation".
- Host binding accepted: `BROWSER_BINDING ... external_browser_id=66158 ... content_hwnd=131810 ie_pid=5904 frame_pid=3332 frame_hwnd=66158 validated=1 lcie_association=frame_validated`.

### Authenticated binding / CEF creation / navigation (PASS)
- IPC session ready (session_id=8786735772313295675). `SESSION_OPENED`, `REQUEST_VALIDATION ... session_ownership=verified`, `NAVIGATION_ACCEPTED`, `TICKET_OWNERSHIP_COMMIT` (host-owned router ticket/provenance=external_agent_correlation).
- CEF: `OnAfterCreated cef_browser_id=1`, `OnBeforeBrowse`, `OnLoadStart`, title `IE Reborn Level 3 Visual Test`, `OnLoadEnd ... url=http://127.0.0.1:31337/phase753-level2/l3-visual-20261230 http_status=200`, `OnLoadingStateChange is_loading=0`.
- Loopback served controlled page twice (200). Sandbox on (`HOST_READY ... sandbox=1`).

### Window hierarchy / resize evidence (objective embedding evidence; visual paint NOT PROVEN)
- Dumps (normal/maximized/restored): `Shell DocObject View` (0x202E2, pid 5904, visible) contains `Chrome_WidgetWin_1` (0x20332, pid 3112, visible, child of 0x202E2) -> `Chrome_RenderWidgetHostHWND` (0x10336, pid 3112, visible); `Internet Explorer_Server` (0x202F6, pid 5904, visible) also child of 0x202E2 (EnumChildWindows order shows CEF before IE_Server).
- Bounds followed content area: normal 784x514 (wr 44,114,828,628) -> maximized 1024x650 (wr 0,78,1024,728) -> restored 784x514. CEF host/render widget matched in all states.
- Screenshots captured (`screenshot-normal/maximized/restored.png`) but **not visually inspectable by this agent**. Instruction requires human-reviewable proof of actual painted Chromium content inside IE; HWND/z-order/navigation/HTTP 200 are insufficient. **Visual rendering: NOT PROVEN**.

### Mouse / keyboard / focus (NOT PROVEN)
- No automated mouse click/keyboard/focus interaction test or page-side result evidence captured by harness. **Interaction: NOT PROVEN. Focus: NOT PROVEN.**

### Shutdown (PARTIAL / NOT PROVEN clean)
- CEF `OnBeforeClose` observed in host.log (`ts=2027-01-01T12:51:23.141Z`, browser_id=1). Host graceful exit true (shutdown-event path worked; `host_graceful=True`).
- IE: `ie_graceful=False` (CloseMainWindow did not exit within grace period; harness force-killed). Agent: `agent_exited=False` (after IE quit/host disconnect agent entered reconnect loop; harness force-killed). Overall `shutdown_clean=False`.
- Required per-component clean graceful shutdown not fully proven.

### Verdict
**LEVEL 3 NOT PROVEN**

Passed/proven: genuine x64 IE frame verification, genuine x86 LCIE content verification, authenticated embedded binding, CEF browser creation, controlled-page HTTP 200 navigation, CEF child HWND/bounds/resize/restored embedding evidence, sandbox+authenticated IPC preserved.
Not proven: actual visible Chromium painted content (screenshot review required), mouse interaction, keyboard/focus, clean graceful shutdown of IE/agent/overall.

No I9.7/I9.8. No Phase 7.6 until genuine Level 3 PASS.

---

## 29. Final authorized Level 3 runtime verification rerun (2027-01-01) — NOT PROVEN

### Authorization / run (single run only)
- Fresh explicit authorization supplied in this task: `YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT`. No previous authorization reused. Exactly one run dispatched; no retry.
- Workflow: `Phase 7.5.3I.9.6 Level 3 genuine IE + CEF visual integration (gated)` (`test-phase753i96-level3-genuine-ie-cef-visual.yml`)
- Run: **53161234962** — https://github.com/Playerz-4/ie-reborn/actions/runs/53161234962
- Branch/head: `phase75-ie-integration` / `5c7dc3844670f9e678d3703369339d0af32621e0` (fix commit for B4/B2/B3/B1 evidence plumbing)
- Jobs: build SUCCESS; scoped experiment SUCCESS (workflow success is **not** Level 3 PASS).
- Artifacts: `level3-genuine-ie-cef-visual-evidence` (206196 bytes), `phase75c-l3-x64`.

### Preflight / CI
- Harness preflight PASS (all checks true). PowerShell parse PASS. Harness validation 53158636410 PASS. I95 build+unit tests 53158648606 PASS (authorization=NO, build/tests only).

### Genuine IE frame / x86 LCIE content / binding / CEF / navigation (PASS)
- Genuine x64 IE frame verified (Microsoft-signed, canonical path, PE x64, Authenticode, HWND/PID). Genuine x86 LCIE content verified (frame_hwnd=66176 frame_pid=2420 content_hwnd=131744 content_pid=1868 arch=x86 exe `C:\Program Files (x86)\Internet Explorer\iexplore.exe`, Microsoft signed).
- Authenticated bind accepted (`validated=1 lcie_association=frame_validated`), host-owned router ticket/provenance, session ownership verified.
- CEF created (`OnAfterCreated browser_id=1`), controlled page loaded HTTP 200, title `IE Reborn Level 3 Visual Test`. Sandbox on. IPC/heartbeat stable.

### Embedding / resize evidence (PASS for bounds/parenting; visual paint still NOT PROVEN)
- Window dumps (normal/maximized/restored): `Shell DocObject View` (0x202A0, pid 1868, visible) contains `Chrome_WidgetWin_1` (0x400C2, pid 5812, visible) -> `Chrome_RenderWidgetHostHWND` (0x20302, pid 5812, visible); `Internet Explorer_Server` (0x202A2, pid 1868) visible sibling. CEF topmost in EnumChildWindows order.
- Bounds: normal 784x514 (44,114,828,628) -> maximized 1024x650 (0,78,1024,728) -> restored 784x514.

### Visible Chromium content (improved evidence, still NOT PROVEN)
- `visual_proof.json`: page-palette-likely=true for normal/maximized/restored (blue border/green marker/white card/light bg detected).
- Page-side ready callback received by loopback: `kind=ready ... ua=Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/156.0.0.0 Safari/537.36 ... title=IE Reborn Level 3 Visual Test ... marker=IE-REBORN-LEVEL3 VISUAL OK id=l3-visual-20261230` (objective proof Chromium page executed JS and was live).
- Screenshots captured for all 3 states. **Still NOT PROVEN for Level 3 PASS** because screenshots were not independently human-reviewed for actual visible Chromium-painted content/text inside IE content area.

### Mouse / keyboard / focus (NOT PROVEN)
- Harness input attempt ran but could not locate CEF render widget HWND due to regex order bug (`class` before `hwnd` in pattern vs dump format); logged `interaction_cef_hwnd=0x0`, `interaction_skipped=no_cef_hwnd`.
- Endpoint received `ready` and `window_focus` events only; no `focus` (input), `keydown`, `input`, or `click` page-side events.
- **Interaction: NOT PROVEN. Focus: NOT PROVEN.**

### Shutdown (PARTIAL improvement, still NOT PROVEN clean)
- Agent: `agent_exited=True`, `agent_shutdown_observed=True` (shutdown-event fix worked; no reconnect-loop force-kill).
- Host: `host_graceful=True`.
- CEF: `host_onbeforeclose_seen_final=True` (`OnBeforeClose` observed).
- IE: `ie_graceful=False` (CloseMainWindow did not exit within 5s grace; harness force-killed). `shutdown_clean=False`, `shutdown_category=INCONCLUSIVE`.

### Post-run harness fix (no new runtime)
- Fixed harness interaction HWND regex order and `visual_proof.json` width/height capture (local/script fix only; no runtime experiment dispatched).

### Verdict
**LEVEL 3 NOT PROVEN**

Proven: genuine x64 IE + genuine x86 LCIE verification, authenticated bind, CEF creation + HTTP 200 Chromium navigation, CEF child HWND/bounds/resize/restored embedding, Chromium page-side JS execution (`ready` callback with Chromium UA/marker), sandbox+authenticated IPC preserved, host+agent graceful shutdown, CEF OnBeforeClose.
Not proven: human-reviewed visible Chromium screenshot content (required), mouse interaction, keyboard/focus, IE graceful shutdown (and therefore overall clean shutdown).

No I9.7/I9.8. No Phase 7.6 until genuine Level 3 PASS.

---

## 30. B1-B4 gap closure (non-runtime engineering/evidence validation, 2027-01-01)

### Baseline / scope
- Starting HEAD: `176d8b0` (Section 29, run 53161234962, runtime commit `5c7dc38`, verdict `LEVEL 3 NOT PROVEN`).
- This pass: **NO** Level 3 runtime workflow dispatch. **NO** genuine IE + Integration Agent + embedded CEF host launched together. No runtime authorization requested/reused.
- Successful integration evidence from 53161234962 preserved (not downgraded): genuine x64 IE frame, genuine x86 LCIE, authenticated bind/provenance/session ownership, CEF embedded in bound HWND, CEF topmost over IE_Server, HTTP 200 navigation, Chromium 156 UA ready callback with correct marker, normal/maximized/restored bounds, sandbox+authenticated IPC stable, host/agent graceful shutdown, CEF OnBeforeClose.

### B1 — Visual screenshot verification (existing artifact inspection)
- Artifact inspected: `level3-genuine-ie-cef-visual-evidence` from run 53161234962 (screenshots normal/maximized/restored, `visual_proof.json`, window dumps, host/agent/endpoint logs).
- Window dumps confirm CEF render widget (`Chrome_RenderWidgetHostHWND` 0x20302 pid 5812) is child of `Chrome_WidgetWin_1` (0x400C2) child of `Shell DocObject View` (0x202A0 pid 1868), visible, bounds matching content area in all states; IE_Server sibling visible but below CEF in EnumChildWindows order.
- Pixel sampling inside exact CEF content rects (read-only local analysis of downloaded screenshots):
  - normal (44,114,828,628, 784x514): samples=25284 blue=395 green=212 white=17519 light=3004
  - maximized (0,78,1024,728, 1024x650): samples=41728 blue=411 green=213 white=22674 light=13567
  - restored (44,114,828,628, 784x514): samples=25284 blue=395 green=212 white=17519 light=3004
- Matches controlled page palette (white card, light bg, blue border, green marker). Chromium page-side ready callback also confirms live Chromium page (`Chrome/156.0.0.0`, marker `IE-REBORN-LEVEL3 VISUAL OK id=l3-visual-20261230`).
- **B1 verdict: NOT PROVEN.** Machine evidence is strong/consistent, but no independent human review of rendered screenshot text/content was performed; palette/z-order/JS callback do not by themselves satisfy "actual visible Chromium-painted content" human-review requirement.

### B2 — Mouse HWND detection regression
- Root cause (confirmed): harness regex expected `class=...Chrome_RenderWidgetHostHWND...hwnd=...` but actual dumps emit `hwnd=... class="Chrome_RenderWidgetHostHWND"`. Result was `interaction_cef_hwnd=0x0`.
- Fix: added `Development/Phase753I96/scripts/Find-CefRenderWidgetHwnd.ps1` (field-order independent; selects render widget under verified `Chrome_WidgetWin_1` parent; de-dupes; rejects missing/ambiguous/malformed/zero/no-host cases; does not select IE_Server). Harness uses helper.
- Regression tests: `Development/Phase753I96/scripts/Test-FindCefRenderWidgetHwnd.ps1` + fixture `Development/Phase753I96/tests/fixtures/windows-53161234962-before-resize.txt` (actual dump). Cases: actual dump, reordered fields, lower-case hex, missing HWND, ambiguous candidates, trident-only, malformed hex, duplicate same HWND. **PASS locally.**

### B3 — Keyboard/focus instrumentation
- Existing controlled page/endpoint already extended in `5c7dc38` to emit/report page-side `ready/focus/keydown/input/click/window_focus` callbacks (machine-readable endpoint log). Harness records checks and distinguishes attempted dispatch from page-side receipt.
- Added `Development/Phase753I96/scripts/Test-Level3EventEvidence.ps1` for event correlation/parsing (ready/focus/keydown/input/click/marker/value present; missing click/keydown fails interaction/focus evidence). **PASS locally.**
- Runtime keyboard/focus behavior remains pending (no runtime experiment). No global keyboard hooks added.

### B4 — Genuine IE graceful shutdown investigation
- Observed: `host_graceful=True`, `agent_exited=True`, `agent_shutdown_observed=True`, `host_onbeforeclose_seen_final=True`, but `ie_graceful=False`, `shutdown_clean=False` (IE force-killed after 5s).
- Likely root cause (evidence-based): harness cleanup closed IE first (`CloseMainWindow`, wait 5s, force-kill) and only then signaled shutdown event for host/agent. Agent still held DWebBrowserEvents2 connection point / COM references during IE close window, which can keep IE frame alive.
- Fix (not runtime-proven): reorder cleanup to signal shutdown event first, wait for agent to detach/exit, wait for host exit, then request IE close and wait; force-kill remains classified as not clean.
- IE graceful exit still requires runtime proof.

### Files changed
- `.github/workflows/test-phase753i96-harness-validation.yml` (adds HWND parser + event evidence tests)
- `Development/Phase753I96/scripts/Run-Level3VisualExperiment.ps1` (use HWND helper; cleanup order for B4; visual_proof width/height fix)
- `Development/Phase753I96/scripts/Find-CefRenderWidgetHwnd.ps1` (new)
- `Development/Phase753I96/scripts/Test-FindCefRenderWidgetHwnd.ps1` (new)
- `Development/Phase753I96/scripts/Test-Level3EventEvidence.ps1` (new)
- `Development/Phase753I96/tests/fixtures/windows-53161234962-before-resize.txt` (new)
- `Development/Phase753I96/reports/LEVEL3_GENUINE_IE_CEF_VISUAL_INTEGRATION_REPORT.md`

### CI / tests
- Local PowerShell parse: PASS (7 scripts, 0 errors).
- Local HWND parser regression: PASS.
- Local event evidence correlation: PASS.
- GitHub-hosted CI: see workflow run recorded in final handoff (harness validation workflow triggered by push; no Level 3 runtime workflow dispatched).

### Security / constraints
- No DLL injection/BHO/ActiveX/unprotected IPC/`--no-sandbox`/policy weakening/registry changes/fake IE/standalone CEF substitution. Authenticode/LPAC/IPC auth/heartbeat/IE verification unchanged. `IE-Reborn/Original/` untouched.

### Final engineering verdict
**READY FOR FINAL LEVEL 3 RUNTIME VERIFICATION** (B2 fixed+tested, B3 instrumentation/tests added, B1 existing screenshots inspected with findings recorded, B4 likely root cause addressed in harness order; runtime proof still required).

Actual Level 3 verdict remains: **LEVEL 3 NOT PROVEN**.

---

## 31. Final authorized Level 3 runtime verification (2027-01-01) — NOT PROVEN

### Authorization / run (single run only)
- Fresh explicit authorization supplied in this task: `YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT`. No previous authorization reused. Exactly one run dispatched; no retry.
- Workflow: `Phase 7.5.3I.9.6 Level 3 genuine IE + CEF visual integration (gated)` (`test-phase753i96-level3-genuine-ie-cef-visual.yml`)
- Run: **53173701048** — https://github.com/Playerz-4/ie-reborn/actions/runs/53173701048
- Branch/head: `phase75-ie-integration` / `ffad089b8cb837d4c04722a896d85eb288c98fec`
- Jobs: build SUCCESS; scoped experiment SUCCESS (workflow success is **not** Level 3 PASS).
- Artifacts: `level3-genuine-ie-cef-visual-evidence`, `phase75c-l3-x64`.

### Preflight
- PASS (all checks true; parsers PASS; required helper scripts present; B1-B4 fixes present). Harness validation CI 53168206014 SUCCESS.

### Genuine IE frame / x86 LCIE content / binding / CEF (PASS)
- Genuine x64 IE frame verified (Microsoft-signed, canonical path, PE x64, Authenticode, HWND/PID).
- Genuine x86 LCIE content verified (frame/content hierarchy validated; `lcie_association=frame_validated`; Microsoft-signed x86 IE content process).
- Authenticated bind accepted (host-owned router ticket/provenance, session ownership verified).
- CEF embedded in bound IE content HWND (`Chrome_WidgetWin_1`/`Chrome_RenderWidgetHostHWND` child of `Shell DocObject View`; CEF topmost over IE_Server sibling). Normal/maximized/restored bounds matched.
- Controlled page HTTP 200, title `IE Reborn Level 3 Visual Test`. Sandbox on. Authenticated IPC/heartbeat stable.

### B1 — Visible Chromium rendering (NOT PROVEN)
- Screenshots captured (normal/maximized/restored). `visual_proof.json` palette-likely true for all states.
- Page-side `ready` callback proves live Chromium execution: `Chrome/156.0.0.0` UA, marker `IE-REBORN-LEVEL3 VISUAL OK id=l3-visual-20261230`, correct title.
- Human visual review of actual painted screenshot content was not completed in this session. Palette/JS/z-order evidence is strong but insufficient by acceptance rule. **B1 NOT PROVEN.**

### B2 — Mouse interaction (PARTIAL / NOT FULL PASS)
- HWND helper selected CEF render widget (interaction coordinates logged; harness log had minor property-name logging bug `hostHwnd` vs `cefHostHwnd`, fixed post-run; target rect used). Mouse click dispatched.
- Page-side evidence: `focus` event on `inp` received; `click` event on `btn` received with marker `IE-REBORN-LEVEL3 CLICKED` and `out=CLICKED:` (state change observed). 
- Missing: input/keydown evidence for typed text (`page_event_input=False`, `page_event_keydown=False`; clicked value empty). Mouse click/state change is objectively evidenced; full interaction+keyboard flow is not. **B2 NOT PROVEN as full PASS criterion** (click proven, text-entry path not proven).

### B3 — Keyboard/focus (NOT PROVEN)
- Page-side `focus` event on input observed (`kind=focus&target=inp`) and window focus observed.
- No `keydown`/`input` page-side callbacks; no confirmed typed text; no Tab-navigation proof. **B3 NOT PROVEN.**

### B4 — Graceful shutdown (NOT PROVEN)
- Agent: `agent_exited=True`, `agent_shutdown_observed=True`.
- Host: `host_graceful=True`.
- CEF: `host_onbeforeclose_seen_final=True` (`OnBeforeClose` observed).
- IE: `ie_graceful=False` (force-killed after grace). `shutdown_clean=False`.
- Cleanup reorder (signal shutdown before IE close) did not resolve IE graceful exit in this run.

### Verdict
**LEVEL 3 NOT PROVEN**

Proven: genuine x64 IE + genuine x86 LCIE, authenticated bind/provenance, CEF embed+topmost+resize, HTTP 200 Chromium page, live Chromium JS ready callback, page-side focus/click state change, sandbox+authenticated IPC, host/agent/CEF graceful shutdown.
Not proven: human-reviewed visible Chromium screenshot content (B1), complete keyboard/focus/text-entry proof (B3), IE graceful shutdown (B4), and full B2 text-entry interaction.

No I9.7/I9.8. No Phase 7.6 until genuine Level 3 PASS.

---

## 32. B1-B4 final gap-closure engineering pass (non-runtime, 2027-01-01)

### Baseline / scope
- Starting HEAD: `664971d` (Section 31, run 53173701048, runtime commit `ffad089`, verdict `LEVEL 3 NOT PROVEN`).
- This pass: **NO** Level 3 runtime workflow dispatch. **NO** genuine IE + Integration Agent + embedded CEF host launched together. No runtime authorization requested/reused.

### B1 — Existing screenshot inspection (run 53173701048, artifact `level3-genuine-ie-cef-visual-evidence`)
- Inspected actual artifact files: `screenshot-normal.png` (75123), `screenshot-maximized.png` (59554), `screenshot-restored.png` (75144), `visual_proof.json`, `windows-before-resize/maximized/restored.txt`, `agent-run.log`, `host.log`, `level2-loopback-served.log`, `timeline.txt`.
- Pixel sampling inside CEF content rects (actual image pixels): normal/restored 784x514 samples=25284 (blue=395 green=212 white=17519 light=3004); maximized 1024x650 samples=41728 (blue=411 green=213 white=22674 light=13567). Palette consistent with controlled CEF test page.
- Correlation: CEF HWNDs topmost under Shell DocObject View in all states; bounds match; Chromium 156 ready callback with marker/title present; click callback changed marker to `IE-REBORN-LEVEL3 CLICKED`.
- **B1 verdict: NOT PROVEN.** Strong machine evidence (pixels in CEF rect, HWND/z-order/bounds, live Chromium JS callbacks) but no independent human visual review of rendered page text/content was completed in this pass. Do not treat palette/callback as visual proof.

### B2/B3 — Keyboard/text-input/focus instrumentation
- Existing instrumentation preserved: page-side `ready/focus/keydown/input/click/window_focus` callbacks in controlled endpoint; harness records page-side evidence; event-correlation tests (`Test-Level3EventEvidence.ps1`) PASS.
- Harness now checks for `Find-CefRenderWidgetHwnd.ps1` in preflight; preflight test updated.
- Run 53173701048 evidence: `focus` (target=inp) and `click` (marker changed) callbacks received; `keydown`/`input` not received (typed value empty). Root cause not conclusively runtime-proven; likely harness input delivery/focus timing issue (SendInput keystrokes not observed as page keydown/input despite focus callback). No global hooks added.
- **B3 remains NOT PROVEN pending runtime proof.**

### B4 — IE graceful shutdown investigation
- Run 53173701048 confirmed reorder (signal shutdown event -> agent detach/exit -> host exit -> IE close) was active in logs: agent exited/shutdown observed at 17:36:06.767, cleanup completed 17:36:12.259, IE still force-killed (`ie_graceful=False`). Agent COM detach was not the sole blocker.
- Harness adjusted: close specific IE frame HWND via `WM_CLOSE` (preferred) with 10s wait, fallback to `CloseMainWindow`; only that PID force-killed as last resort (still classified not clean). No unrelated IE windows targeted.
- Remaining uncertainty: genuine IE frame may ignore WM_CLOSE in this embedded-child/automation context or require additional frame-lifecycle conditions; cannot be conclusively resolved without runtime. **B4 NOT PROVEN.**

### Tests / CI
- Local parse: PASS (harness/scripts). Local `Test-FindCefRenderWidgetHwnd.ps1`: PASS. Local `Test-Level3EventEvidence.ps1`: PASS.
- Existing harness validation CI 53168206014 SUCCESS (ffad089). New CI to be recorded from push of this commit.

### Final engineering verdict
**NOT READY FOR FINAL LEVEL 3 RUNTIME VERIFICATION** (B1 human visual review still required; B3 keydown/input runtime proof still missing; B4 IE graceful exit still unresolved in runtime evidence).

Actual Level 3 verdict remains: **LEVEL 3 NOT PROVEN**.

---

## 33. B1/B3/B4 readiness investigation (non-runtime, 2027-01-01)

### Baseline / scope
- Starting HEAD: `058df77` (Section 32). Runtime 53173701048, Section 31, verdict `LEVEL 3 NOT PROVEN`, engineering verdict `NOT READY`.
- This pass: **NO** Level 3 runtime workflow dispatch. **NO** genuine IE + Integration Agent + embedded CEF host launched together. No authorization requested/reused.

### B1 — Screenshot review (53173701048)
- Artifacts retrieved and packaged for manual review: `Development/Phase753I96/artifacts/b1-review-53173701048/` (`screenshot-normal.png`, `screenshot-maximized.png`, `screenshot-restored.png`, `visual_proof.json`, window dumps).
- Machine inspection (actual pixels in CEF rect): normal/restored 784x514 samples=25284 (blue=395 green=212 white=17519 light=3004); maximized 1024x650 samples=41728 (blue=411 green=213 white=22674 light=13567). Consistent with controlled Chromium test-page palette.
- Correlation: CEF HWNDs topmost under Shell DocObject View with matching bounds (all states); Chromium ready callback (`Chrome/156.0.0.0`, marker/title) and click callback state change observed.
- **B1 NOT PROVEN.** No independent human visual review completed by this agent. Packaged screenshots require human confirmation of visibly painted Chromium content inside original IE content area.

### B3 — Keyboard/text-input investigation
- 53173701048: focus callback (`target=inp`) and click callback (marker changed) received; no `keydown`/`input` callbacks; clicked value empty.
- Investigation: focus reached input (DOM focus event), but SendInput keystrokes not observed as page keydown/input. Likely harness input-delivery/focus sequencing (Win32 foreground/focus vs CEF render widget) rather than missing page instrumentation.
- Change (instrumentation only, no runtime proof): harness now sets explicit Win32 focus to CEF render widget, uses KEYEVENTF_UNICODE text input, adds step logs. Preflight requires HWND helper. Event correlation tests remain PASS.
- **B3 NOT PROVEN** (needs runtime page-side keydown/input/value evidence).

### B4 — IE graceful shutdown investigation
- 53173701048: agent/host/CEF graceful; IE still force-killed after reorder (agent detached before IE close). Not solely agent COM-ref hold.
- Change: harness sends `WM_CLOSE` to specific IE frame HWND (Shell.Application window HWND) and waits 10s before force-killing that PID only; still classified non-clean if forced. No unrelated IE processes/windows targeted.
- **B4 NOT PROVEN** (requires runtime confirmation).

### Tests / CI
- Local parse: PASS. `Test-FindCefRenderWidgetHwnd.ps1`: PASS. `Test-Level3EventEvidence.ps1`: PASS.
- CI: harness validation workflow expected on push (see run ID in handoff).

### Final engineering verdict
**NOT READY FOR FINAL LEVEL 3 RUNTIME VERIFICATION** (B1 human screenshot review pending; B3 runtime keydown/input proof missing; B4 IE graceful exit unproven).

Actual Level 3 verdict remains: **LEVEL 3 NOT PROVEN**.

---

## 34. Final Level 3 verification preparation (non-runtime, 2027-01-02)

### Baseline / scope
- Starting HEAD: `38de7dc` (Section 33). Latest runtime `53173701048` (ffad089). Verdict `LEVEL 3 NOT PROVEN` / engineering `NOT READY`.
- This pass: **NO** Level 3 runtime workflow dispatch. **NO** genuine IE + Integration Agent + embedded CEF host launched together. No authorization reused/assumed.

### B1 — Screenshot review handoff (complete as handoff; human confirmation pending)
- Verified package exists: `Development/Phase753I96/artifacts/b1-review-53173701048/` with original unmodified files: `screenshot-normal.png` (75123), `screenshot-maximized.png` (59554), `screenshot-restored.png` (75144), `visual_proof.json`, normal/maximized/restored window dumps.
- Added `review.html` (gallery) and `README.md` checklist for human visual review.
- Machine evidence (supporting only): CEF rect palette consistent in all states; HWND dumps show CEF topmost under Shell DocObject View with matching bounds; Chromium ready/click callbacks present.
- **Human visual confirmation: PENDING. B1 remains NOT PROVEN.** No claim of human visual verification.

### B3 — Keyboard/text-input investigation (instrumentation improved; runtime proof pending)
- Evidence from 53173701048: focus callback on `inp` and click state change received; `keydown`/`input` absent; value empty.
- Investigation: focus reached DOM input (callback observed) but keystrokes not observed as page keydown/input; likely foreground/focus/input-delivery mismatch for cross-process CEF render widget.
- Harness changes (no global hooks): explicit Win32 SetFocus to CEF render widget, KEYEVENTF_UNICODE SendInput text, PostMessage WM_CHAR/WM_KEY fallback to render widget HWND, step logging. Preflight checks HWND helper. Existing event-correlation tests still PASS.
- **B3 NOT PROVEN** until runtime page-side keydown/input/value evidence.

### B4 — IE graceful shutdown investigation (improved; runtime proof pending)
- 53173701048: agent/host/CEF graceful; IE force-killed after detach reorder. WM_CLOSE fix from 058df77 was not runtime-tested in 53173701048.
- Current harness: signal shutdown -> wait agent detach/exit -> wait host -> WM_CLOSE specific IE frame HWND (Shell window) + 10s wait -> force-kill only that PID, classified non-clean. No unrelated IE windows/processes targeted.
- Root cause still not conclusively proven by runtime (possible frame-lifecycle/child-process/modal/UI dependency). **B4 NOT PROVEN.**

### Tests / CI
- Local parse: PASS (6 scripts). `Test-FindCefRenderWidgetHwnd.ps1`: PASS. `Test-Level3EventEvidence.ps1`: PASS.
- CI: harness validation workflow runs on push (recorded below).

### Final engineering verdict
**NOT READY FOR FINAL LEVEL 3 RUNTIME VERIFICATION** (B1 human visual confirmation pending; B3 runtime keydown/input/value proof missing; B4 IE graceful-exit runtime proof missing).

Actual Level 3 verdict remains: **LEVEL 3 NOT PROVEN**.

---

## 35. Final Level 3 preflight (non-runtime, 2027-01-02)

### Baseline
- HEAD: `8f227e4ae07cf387531462353a057ab9fdfcf3da` (`phase75-ie-integration`), working tree clean (tracked). 
- Latest harness CI: 53192415823 (SUCCESS, same HEAD). Latest runtime: 53173701048.

### B1 — Screenshot review
- Package verified intact: `Development/Phase753I96/artifacts/b1-review-53173701048/` (normal/maximized/restored PNGs 1024x768, visual_proof.json, window dumps, review.html, README.md).
- Machine checks: files exist/openable, dimensions consistent, CEF bounds match dumps (normal/restored 784x514, maximized 1024x650), CEF topmost under Shell DocObject View, Chromium ready/click callbacks present.
- **Human visual confirmation: PENDING. B1 remains NOT PROVEN.** No historical screenshots modified.

### B3 — Keyboard/text-input readiness
- Present: HWND helper (`Find-CefRenderWidgetHwnd.ps1`), preflight checks, explicit Win32 focus + SendInput unicode + WM_CHAR/WM_KEY fallback, page-side ready/focus/keydown/input/click callbacks, event-correlation tests.
- Regression tests PASS locally: `Test-FindCefRenderWidgetHwnd.ps1`, `Test-Level3EventEvidence.ps1`. Harness validation CI PASS.
- Runtime gap: no page-side keydown/input/value evidence yet (53173701048 showed focus/click only). **B3 runtime-unproven.**

### B4 — IE shutdown readiness
- Sequence in harness: shutdown event -> agent detach/exit wait -> host exit wait -> WM_CLOSE specific IE frame HWND + 10s wait -> force-kill only that PID (classified non-clean). Host/agent/IE recorded separately.
- 53173701048 (pre-WM_CLOSE fix) still showed `ie_graceful=False`; WM_CLOSE-specific-frame fix not runtime-tested. Root cause not conclusively proven.
- **B4 runtime-unproven.**

### Security/harness preflight
- Parser/preflight/HWND/event-evidence checks present; `${PID}_` interpolation present; sandbox/IPC/LPAC/CEF SHA-256/Auth/heartbeat/LCIE verification unchanged. No global hooks/injection/policy weakening. `IE-Reborn/Original/` untouched.

### Final engineering verdict
**NOT READY FOR FINAL LEVEL 3 RUNTIME VERIFICATION** (B1 human visual confirmation pending; B3 keydown/input/value runtime proof missing; B4 IE graceful-exit runtime proof/root cause unresolved).

Actual Level 3 verdict remains: **LEVEL 3 NOT PROVEN**. No runtime workflow dispatched.

---

## 36. Final controlled Level 3 runtime verification (single authorized run, 2026-12-30 / recorded 2027-01-02)

### Baseline / gates
- Branch/HEAD at dispatch: phase75-ie-integration / 756794f9633c453901ca6309f5291098d2fd6d6 (expected 756794). Working tree clean (tracked); untracked artifact/build dirs preserved. IE-Reborn/Original/ untouched.
- Gate A: user explicitly confirmed they personally inspected Development/Phase753I96/artifacts/b1-review-53173701048/review.html and that screenshots visibly show Chromium webpage content inside the original IE content area ("gate a is comfirmed").
- Gate B: fresh exact authorization supplied for this execution task: YES_AUTHORIZE_PHASE753I96_LEVEL3_GENUINE_IE_CEF_VISUAL_RUNTIME_EXPERIMENT. No reuse. Exactly one run dispatched; no retry.

### Preflight / non-runtime checks
- Harness validation (non-runtime, workflow_dispatch): run **53260990490** on 756794 = **SUCCESS** (syntax + preflight-only + HWND parser + event-evidence tests). https://github.com/Playerz-4/ie-reborn/actions/runs/53260990490
- Local full harness preflight execution blocked by machine AV (environmental); scripts unchanged from CI-validated state.

### Runtime workflow (single run)
- Workflow: 	est-phase753i96-level3-genuine-ie-cef-visual.yml
- Run: **53261053559** (SUCCESS workflow jobs) — https://github.com/Playerz-4/ie-reborn/actions/runs/53261053559
- Build job 164939939684: PASS (CEF 156 SHA256 gate PASS, Phase75CHost x64 built sandbox ON, RebornIeIntegrationAgentI95 x64 built).
- Level3 job 164940916231: PASS (LPAC ACL applied, experiment completed, evidence uploaded).
- Evidence artifact: level3-genuine-ie-cef-visual-evidence (artifact 18450956488).

### Genuine IE / LCIE verification (PASS)
- Frame: genuine x64 iexplore.exe discovered/verified (C:\Program Files\Internet Explorer\iexplore.exe, hwnd 66156, pid 4644, arch x64, Authenticode Microsoft, canonical/native/PE/HWND-PID checks).
- Content/LCIE: genuine x86 content process verified (C:\Program Files (x86)\Internet Explorer\iexplore.exe, content_hwnd 131808, content_pid 4592, content_arch x86, frame_pid 4644, Authenticode Microsoft). Hierarchy selected Shell DocObject View (parent of Internet Explorer_Server).

### Binding / CEF embedding / navigation (PASS)
- Authenticated IPC session: session_id 7136544523565149217, client agent pid 8176. BrowserInstanceBind sent/validated (frame/content HWND+PID, lcie_association=frame_validated). Host-owned router ticket/provenance/session ownership committed (client_corr_ticket=1, router_ticket=1, external_browser_id=66156).
- Embedded CEF browser created (manager_instance_id=1, cef_browser_id=1). CEF dispatch + OnBeforeBrowse/OnLoadStart/OnLoadEnd http_status=200 for controlled page http://127.0.0.1:31337/phase753-level2/l3-visual-20261230 (title IE Reborn Level 3 Visual Test).
- Window dumps: CEF Chrome_WidgetWin_1 (pid 5996, 0x20332) + Chrome_RenderWidgetHostHWND (0x10336) are children of Shell DocObject View (pid 4592, 0x202E0) with same bounds as visible Internet Explorer_Server sibling (0x202E2) in normal/maximized/restored dumps (normal/restored 44,114,828,628 784x514; maximized bounds per dump). No separate CEF top-level window evidenced.

### B1 — Visible Chromium rendering (NOT PROVEN)
- Screenshots captured: normal/maximized/restored (1024x768). Machine visual_proof: page palette likely true for all states (blue/white/green/light present). Chromium ready callback confirms live page: Chrome/156.0.0.0, marker IE-REBORN-LEVEL3 VISUAL OK id=l3-visual-20261230.
- **Human visual confirmation for this run's screenshots: NOT OBTAINED.** (Gate A confirmation was for prior run 53173701048 package.) Actual rendered content must be visually reviewed. B1 remains NOT PROVEN.

### B2 — Mouse interaction (PASS, evidence-supported)
- Render-widget HWND selected (0x10336). Page-side focus/click callbacks received. Click state change observed: kind=click target=btn ... marker=IE-REBORN-LEVEL3 CLICKED out=CLICKED:\t (state changed). No regression observed.

### B3 — Keyboard/text input (NOT PROVEN / PARTIAL)
- Target HWND identified/validated (0x10336). Focus request issued; page-side focus callback received (kind=focus target=inp).
- Keyboard events dispatched (Unicode SendInput + WM_CHAR/WM_KEY fallback). Page-side keydown/input callbacks received: keydown target=inp key=Tab, input target=inp len=1 value=\t.
- **Not proven:** intended Unicode text L3OK was not observed as page input value; observed value became tab character. No evidence of L3OK text entry, no actual L3OK field-value verification, and no explicit focus-leave/return transition evidence beyond tab event. B3 not fully satisfied.

### Resize/restore (evidence captured; visual NOT PROVEN)
- Normal/maximized/restored screenshots and HWND dumps captured; bounds changed/restored per harness logs. Visual rendering still requires human confirmation.

### B4 — Shutdown (NOT PROVEN)
- Agent shutdown observed (SHUTDOWN_EVENT_SIGNALED, agent exited). Host graceful shutdown true. CEF OnBeforeClose observed (host_onbeforeclose_seen_final=True). IPC closed after agent exit.
- IE frame WM_CLOSE sent to specific HWND (66156); IE did **not** exit gracefully within wait (ie_graceful=False, shutdown_clean=False, forced termination classified non-clean). No unrelated IE windows targeted by harness logic.
- B4 remains NOT PROVEN.

### Security (preserved)
- Genuine IE/LCIE Authenticode + architecture/path/HWND-PID/TOCTOU checks preserved. Authenticated named-pipe IPC + DPAPI bootstrap + HMAC-SHA256 + host-issued session IDs + ticket provenance preserved. CEF sandbox ON (sandbox=1), embedded host, no --no-sandbox. LPAC ACL applied. No injection/BHO/ActiveX/unauthenticated IPC/policy weakening. IE-Reborn/Original/ untouched.

### Final verdict
**LEVEL 3 NOT PROVEN**

Rationale: genuine x64 IE + genuine x86 LCIE, authenticated bind/provenance/session ownership, embedded CEF browser, HTTP 200 + Chromium 156 ready callback, mouse click state change, resize dumps/screenshots, sandbox+IPC, and graceful host/agent/CEF OnBeforeClose are evidenced. However PASS criteria not fully met: B1 human visual confirmation for this run's screenshots not obtained; B3 lacks proven L3OK Unicode text entry/actual field value and focus leave/return proof (only tab keydown/input observed); B4 IE did not exit gracefully (force-killed, non-clean).

No I9.7/I9.8. No Phase 7.6 before genuine Level 3 PASS.

---

## 37. B3/B4 investigation + harness hardening (non-runtime, 2027-01-02)

### Baseline
- HEAD at start: dba882c45629d27941e072a49bb61618ca8a4ab0 (phase75-ie-integration). Report Section 36 reviewed. Working tree clean (tracked).
- No new runtime workflow dispatched. No genuine IE + Integration Agent + embedded CEF host launched together. **No fresh runtime authorization supplied for this execution task** (string not provided as explicit authorization; prior authorization not reused).

### B1 status (human confirmation recorded)
- User explicitly confirmed: screenshots from run **53261053559** show Chromium content inside the original IE content area. **B1 recorded as human-confirmed for run 53261053559.** (No runtime re-review performed.)

### B3 — Keyboard/text input root-cause investigation
- Run 53261053559 evidence (level2-loopback-served.log): focus callback on inp received; keydown Tab received; input callback received with alue=\t (len 1); click callback showed CLICKED:\t. No L3OK text observed.
- Harness (before): mixed methods in one sequence — SendInput Unicode (Text('L3OK')), then PostMessage WM_CHAR L3OK, then SendInput VK_TAB, then PostMessage WM_KEYDOWN/WM_KEYUP TAB. This violated "do not blindly send all input methods simultaneously" and made attribution ambiguous.
- Diagnosis (source evidence): SendInput VK_TAB clearly reached the page (keydown Tab + input \t observed), proving the foreground/focus path worked at least at Tab time. L3OK likely was not committed as page value before tab (timing/focus/method mixing; possible focus not yet established when L3OK was sent). The double-post WM_CHAR fallback could not be confirmed helpful and risked duplicate/confusing delivery.
- Fix (harness): single deterministic method (SendInput only). Sequence now: foreground IE frame, click input, **poll endpoint log for kind=focus&target=inp**, send Unicode L3OK via SendInput KEYEVENTF_UNICODE only, **poll for kind=input&target=inp.*value=L3OK**, send VK_TAB via SendInput only, **poll for keydown Tab**, click button and **poll for click callback** (captures actual resulting value/marker), click input again and **poll for second focus callback** (focus return). Logs actual event lines/observed booleans. No WM_CHAR/WM_KEY posting in normal path. No global keyboard hooks.
- Limitation: this is instrumentation/readiness hardening only; no runtime proof obtained in this pass. Tab-vs-text-entry semantics remain to be proven by runtime evidence showing actual input.value === "L3OK".

### B4 — IE graceful shutdown investigation
- Run 53261053559: agent/host/CEF OnBeforeClose graceful; IE force-killed after 10s (ie_graceful=False, shutdown_clean=False). WM_CLOSE was sent to HWND 66156.
- Harness issue found (source): cleanup selected the first non-zero Shell.Windows() HWND (not necessarily the specific test IE frame) and used only WM_CLOSE. This was not strictly specific-window selection by test PID/HWND.
- Fix (harness): target only the specific test IE window by matching stored $win.HWND or the launched IE PID (GetWindowThreadProcessId check). Prefer IWebBrowser2.Quit() (documented COM graceful close) first; fallback to WM_CLOSE on that specific HWND only; final fallback CloseMainWindow() only on the specific launched process object. Keep 10s wait; force-kill remains only that specific PID and is still classified non-clean. No unrelated IE windows/processes targeted.
- Root cause still not runtime-proven: IE may be blocked by UI prompt/lifecycle state after close request on CI desktop; Quit() is evidence-supported but requires runtime confirmation. No timeout increase; no hidden lifecycle defect.

### Regression tests (local)
- Harness syntax (ParseInput): PASS.
- Test-FindCefRenderWidgetHwnd.ps1: PASS.
- Test-Level3EventEvidence.ps1: PASS.

### Files changed (this pass)
- Development/Phase753I96/scripts/Run-Level3VisualExperiment.ps1 (B3 single-method input + event polling; B4 specific-window Quit()/WM_CLOSE handling)
- Development/Phase753I96/reports/LEVEL3_GENUINE_IE_CEF_VISUAL_INTEGRATION_REPORT.md (this section)

### Security
- No sandbox/LPAC/IPC/auth/Authenticode/TOCTOU/provenance changes. No global hooks, no injection/BHO/ActiveX, no --no-sandbox, no policy weakening. IE-Reborn/Original/ untouched.

### Runtime-only requirements remaining
- Fresh explicit authorization for one combined runtime experiment.
- B3 runtime proof: page-side keydown/input callbacks and actual input.value === "L3OK" (and focus return) in served event log/timeline.
- B4 runtime proof: specific test IE process exits gracefully after Quit/close request; no force-kill.
- Reconfirm no regression in already-passing embed/navigation/click/sandbox/IPC.

### Final verdict
**LEVEL 3 NOT PROVEN**

B1 is human-confirmed for run 53261053559. B3/B4 have source-level hardening but no new runtime proof.

---

## 38. Harness validation for B3/B4 fixes (non-runtime, 2027-01-02)

### Baseline
- HEAD: 42ffdab16c227b10533b4ef5655c29e7a2a0cbd1 (phase75-ie-integration). Section 37 reviewed. Working tree clean (tracked). IE-Reborn/Original/ untouched.
- No runtime workflow dispatched. No genuine IE + Integration Agent + embedded CEF host launched together. No authorization reused/requested.

### Static / source validation (B3)
- Confirmed in Run-Level3VisualExperiment.ps1: single deterministic input method (SendInput Unicode for L3OK, SendInput VK_TAB for Tab). No PostText/PostKey call sites in the normal path (unused C# helper definitions remain only; no ambiguous mixed dispatch).
- Sequence present: identify/validate CEF render-widget HWND; foreground specific IE frame; click input; poll endpoint log for kind=focus&target=inp; send L3OK; poll for kind=input&target=inp.*value=L3OK; send Tab; poll for kind=keydown&target=inp&key=Tab; click button; poll for kind=click&target=btn; refocus input; poll for second focus callback (minCount 2). Actual event lines logged.
- Tests distinguish dispatch from page-side processing via endpoint-log event correlation (Test-Level3EventEvidence.ps1).

### Static / source validation (B4)
- Confirmed: shutdown event signaled; waits for agent/host; then targets only specific test IE frame (match stored $win.HWND or launched IE PID via GetWindowThreadProcessId); prefers IWebBrowser2.Quit(); fallback WM_CLOSE to that specific HWND; fallback CloseMainWindow() on specific launched process object only; waits 10s ($ie.WaitForExit(10000) unchanged); force-kills only specific $ie.Id and classifies non-clean (shutdownOk=False, ieGraceful remains false). No first-arbitrary-Shell.Windows selection. No unrelated process targeting.

### PowerShell AST parse (local, ParseInput to avoid local AV file-read block)
- PASS: Run-Level3VisualExperiment.ps1, Find-CefRenderWidgetHwnd.ps1, Test-FindCefRenderWidgetHwnd.ps1, Test-Level3EventEvidence.ps1, Test-Level3HarnessPreflight.ps1, Start-Level2LoopbackEndpoint.ps1, Apply-CefRuntimeLpAc.ps1, Download-Cef156.ps1.

### GitHub-hosted Windows validation (actual execution)
- Workflow: Test Phase 7.5.3I.9.6 Harness Preflight Validation (no runtime) (.github/workflows/test-phase753i96-harness-validation.yml)
- Run: **53297520389** — SUCCESS — https://github.com/Playerz-4/ie-reborn/actions/runs/53297520389
- Exact tested commit: 42ffdab16c227b10533b4ef5655c29e7a2a0cbd1 (job 165055712394, windows-latest)
- Steps executed: checkout; harness syntax + preflight-only validation; HWND parser regression tests; event evidence correlation tests; artifact upload.
- Artifact: phase753i96-harness-validation (downloaded/inspected).

### CI artifact results (actual)
- Preflight summary: parse PASS (Run-Level3VisualExperiment/Start-Level2LoopbackEndpoint/Apply-CefRuntimeLpAc/Test-Level3HarnessPreflight); shutdown_event_name_format PASS; preflight_missing_exe_fails PASS (exit=1, preflight_json=True); preflight_missing_helper_fails PASS (exit=1, preflight_json=True); preflight_invalid_artifact_dir_fails PASS (exit=1); preflight_only_dummy_passes PASS (exit=0, json_ok=True, no_launch=True); no_runtime_launch_markers PASS. OVERALL PASS.
- HWND parser: actual_dump/reordered_fields/hex_case PASS; missing/ambiguous/trident_only/malformed_hex rejected PASS; duplicate deduped PASS. OVERALL PASS.
- Event evidence correlation: ready/focus/keydown/input/click/marker_changed/clicked_value PASS; no_click_fails_interaction PASS; no_keydown_fails_focus PASS. OVERALL PASS.

### Coverage / gaps (non-runtime)
- Workflow is x64 windows-latest only; no dedicated x86 job in this workflow. No dedicated B4 shutdown-ordering/process-identification script test exists (B4 validated by source inspection + existing preflight/harness parse). Keyboard instrumentation is covered by event-correlation tests and source inspection, not by a runtime keyboard path.

### Security preserved
- Genuine IE/LCIE/Auth/arch/HWND/TOCTOU/authenticated IPC/DPAPI/HMAC/session IDs/ticket provenance/CEF sandbox/LPAC/heartbeat unchanged. No injection/BHO/ActiveX/unauthenticated IPC/--no-sandbox/policy weakening. IE-Reborn/Original/ untouched.

### Remaining runtime-only requirements
- One fresh-authorized Level 3 runtime experiment (exact authorization for this task only).
- Prove actual page-side L3OK value, keydown/input callbacks, focus return, and genuine IE graceful process exit.
- Reconfirm preserved embed/mouse/sandbox/IPC behavior.

### Final verdict
**HARNESS VALIDATION PASS — READY FOR FRESH AUTHORIZATION**

Actual Level 3 verdict remains: **LEVEL 3 NOT PROVEN**.
