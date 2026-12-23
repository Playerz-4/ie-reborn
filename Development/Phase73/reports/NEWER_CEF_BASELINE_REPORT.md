# Newer CEF Baseline Report (Phase 7.3D.2)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — no download/build/install/launch performed

## 1. Candidate selection (VERIFIED from CEF branches page)

CEF tracks even-numbered Chromium milestones. Supported branches as of `branches_and_building`:

| Channel | Branch | Version | Chromium milestone | Status | Last refresh | Windows build reqs (summary) |
|---|---:|---:|---:|---|---|---|
| Beta | 8195 | 160 | 160 | Supported (Beta) | Sep 1, 2027 | Win 10+ deploy, VS2022 17.13.4, Win 10.0.28000.2270 SDK, Ninja |
| Extended | 8078 | 156 | 156 | Supported (Extended) | Jan 4, 2027 | Win 10+ deploy, VS2022 17.13.4, Win 10.0.28000.2270 SDK, Ninja |
| LTS | 7871 | 150 | 150 | Supported (LTS) | Apr 13, 2027 | Win 10+ deploy, VS2022 17.13.4, Win 10.0.26100.7705 SDK, Ninja |

Legacy/unsupported newer-than-150 but older-than-160 examples: 8127 (158, Nov 2026) is listed under Legacy Unsupported; 8037 (154), 7977 (152), 7922 (151), etc.

**Suitable "newer stable" candidate:** there is **no newer non-beta supported branch than 156** at the time of evidence. 160/8195 is newer but **Beta**. 158/8127 is newer than 156 but **Legacy Unsupported**. Therefore the realistic newer candidate for evaluation is **CEF 160 / branch 8195 (Beta)**, with 158 noted only as historical reference.

## 2. CEF 160 (8195, Beta) — observed facts

| Field | Value | Evidence |
|---|---|---|
| CEF sample version | `158.0.1+g6ee3fb9+chromium-158.0.8127.18` seen on stable docs pages; 160/8195 listed as Beta branch | CEF docs headers / branches page |
| Beta branch | 8195 / 160 / Dec 2026 / last refresh Sep 1, 2027 | branches page |
| Build requirements | same class as 156: Win10+ deployment, VS2022 17.13.4, Win 10.0.28000.2270 SDK, Ninja | branches page |
| Sandbox model | same M138+ bootstrap model (sandbox docs unchanged in structure) | sandbox_setup.md |

*Note:* exact 160.x CEF+Chromium commit hashes were not pinned locally because no 160 binary was downloaded; branch/version is verified from CEF docs only.

## 3. Improvements over CEF 156 (ESTIMATE / QUALIFIED)

- Newer Chromium security fixes and web-platform fixes (general CEF/Chromium property). ESTIMATE.
- Longer remaining support window for 160 once it becomes stable (Beta listed with Sep 1, 2027 refresh). VERIFIED date, ESTIMATE benefit.
- Same API family (CEF3); minor-version API changes possible per CEF versioning scheme (`X.Y.Z...`, Y changes when CEF C/C++ API changes). UNVERIFIED for 160-specific API deltas.

## 4. Risks / disadvantages vs CEF 156

| Area | Assessment |
|---|---|
| Stability | Beta channel is less proven than Extended 156. |
| API/embedding changes | Possible minor CEF API differences (`Y` may change) and Chromium behavior changes; requires compile/test validation. UNVERIFIED. |
| Build/CI | Same toolchain class; C2 workflow would need new URL + SHA256 + smoke validation. Low code churn expected but UNVERIFIED. |
| Dependencies/licensing | Same BSD/Chromium third-party/CREDITS model; codec/Widevine obligations remain. Possible dependency drift. UNVERIFIED. |
| Existing project fit | C2/Phase73 currently pinned to 156.0.35/8078; moving to 160 means re-baselining hashes, binary layout assumptions, and retesting. |
| Sandbox | Same model (bootstrap + sandbox_info). No `--no-sandbox`. |

## 5. Comparison to CEF 156

- **CEF 156 advantage:** already integrated, pinned, SHA256-verified in CI, local packages present, Extended support, known C2 build PASS.
- **Newer CEF advantage:** newer Chromium base/security fixes and future support once promoted stable.
- **Recommendation signal:** do not upgrade blindly during investigation; 156 is the safest current baseline. Plan upgrade path to next stable/extended CEF after D.2/D.3 decisions and with CI verification.

## 6. Unresolved

- Exact 160 stable promotion date/status at decision time.
- API delta between 156.0.35 and 160-branch CEF.
- Binary distribution availability/checksums for selected 160 build (not downloaded).
- Any regression in sandbox/bootstrap packaging for our specific C2 pattern.
