# Phase 7.3D.2 Final Report — Clean-Room Renderer Baseline Selection

**Date:** 2026-12-23  
**Phase type:** Investigation and documentation only  
**Final recommendation:** `CEF_156_RECOMMENDED`

## Selected foundation

- **CEF 156 (branch 8078, Extended)** — `156.0.35+gee5e2fa+chromium-156.0.8078.149`
- CEF commit: `ee5e2fa6b9f1e76853dbb0e88f866bbbca58ee78` (VERIFIED: local README.txt, CEF branch, GitHub PR #4401)
- Chromium: `156.0.8078.149` @ `9f3bdf990179fe1c34dbeb23fef51d8b854c6410` (VERIFIED)
- Local packages: x64 `Development/cef/x64` (`windows64`), x86 package present; C2 CI pins x86 SHA256 `0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C`, x64 `F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE` (VERIFIED)

## Why

CEF 156 is the only candidate already proven in this repo: pinned, SHA256-verified CI download/build, sandbox bootstrap (`USE_SANDBOX ON`, `CEF_USE_BOOTSTRAP`), x86/x64 C2 artifacts, and compatibility with the existing ReB0rn host/process/bridge/window interfaces without architectural redesign. It is BSD-licensed (no GPL-3.0 Jade code) and supports per-user file deployment.

## Alternatives considered

| Option | Verdict | Reason |
|---|---|---|
| Newer CEF (160/8195 Beta) | Not selected now | Newer Chromium base, but Beta (not stable). 158/8127 is legacy/unsupported; 156 is the newest supported non-beta Extended branch in CEF docs. Migration requires re-pin/retest. |
| Direct Chromium Content API embedder | Not selected | Technically possible and clean-room, but very high build/CI/maintenance/security-integration cost; not feasible on current infra. |
| Jade/Vega | Rejected earlier (D.1A/D.1B) | GPL-3.0, Win10/11 blocked, HKLM/admin/Root-CA/Elevation-Policy incompatible. |

## Advantages / disadvantages

**Advantages:** proven CI/build; sandbox bootstrap pattern already implemented; per-user packaging; x86/x64; BSD + credits present; fits existing Phase 7.3D interfaces and C2; no Jade code.

**Disadvantages:** Extended support ends per CEF schedule (last refresh Jan 4 2027, per CEF page); CEF extension runtime is not genuine Chrome CRX/MV3; M138+ bootstrap constraints; codec/Widevine/patent redistribution review still needed.

## Windows 11 / security / deployment / extensions

- **Windows 11:** CEF 156 deployment target Win10+ (VERIFIED). Genuine IE ActiveX/BHO/DocObject hosting on Win11 remains separately UNRESOLVED/BLOCKED (ASR C.3, retired IE surface).
- **Security:** sandbox supported and enforced in C2; no `--no-sandbox`; no Protected Mode/policy bypass. Named-pipe ACL/PID authentication remains to be implemented before any authenticated-IPC claim.
- **Per-user:** feasible under `%LOCALAPPDATA%\IE-Reborn\` with no HKLM/admin/service.
- **CRX extensions:** not supported as genuine Chrome extension runtime in CEF 156; future genuine support would require major additional engineering (and likely a different integration path).

## Remaining blockers

1. Phase 7.3C runtime activation evidence still blocked (ASR/authorization) — separate from renderer baseline.
2. Named-pipe OS ACL + client PID/SID authentication not implemented (no authenticated IPC claim).
3. Full third-party/codec/Widevine redistribution legal review for selected CEF build.
4. CEF 156 aging: plan controlled upgrade to next stable/extended CEF with SHA256 pin + CI smoke.
5. Genuine IE Win11 DocObject hosting unproven.

## Reports produced

`CEF_156_BASELINE_REPORT.md`, `NEWER_CEF_BASELINE_REPORT.md`, `CHROMIUM_CONTENT_API_BASELINE_REPORT.md`, `RENDERER_SECURITY_COMPARISON.md`, `RENDERER_PER_USER_DEPLOYMENT_COMPARISON.md`, `RENDERER_EXTENSION_COMPATIBILITY_REPORT.md`, `RENDERER_LICENSE_AND_REDISTRIBUTION_COMPARISON.md`, `REBORN_RENDERER_INTERFACE_COMPATIBILITY.md`, `RENDERER_BUILD_AND_CI_FEASIBILITY.md`, `PHASE_7_3D2_FINAL_REPORT.md`.

## Final status

```text
PHASE 7.3D.2 STATUS: COMPLETE
INVESTIGATION ONLY: YES
RENDERER DOWNLOADED: NO
RENDERER BUILT: NO
RENDERER INSTALLED: NO
RENDERER LAUNCHED: NO
REGISTRY MODIFIED: NO
JADE GPL CODE COPIED: NO
LAUNCH GUARD MODIFIED: NO
ORIGINAL/ MODIFIED: NO
C2 MODIFIED: NO
C3 MODIFIED: NO
PHASE 7.3E STARTED: NO
PHASE 7.3F STARTED: NO
```
