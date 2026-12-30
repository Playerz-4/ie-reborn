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
