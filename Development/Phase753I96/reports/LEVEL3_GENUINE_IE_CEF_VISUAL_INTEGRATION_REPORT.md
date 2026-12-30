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
