# Phase 7.3D.1A Final Report — Vega Source, Chromium Provenance and Licensing Audit

**Date:** 2026-12-23  
**Phase type:** Investigation and documentation only  
**Final decision:** **`CONDITIONALLY APPROVED — LICENSING REVIEW REQUIRED`**

> This decision does **not** authorize downloading, building, integrating, or distributing Vega. That requires a separate implementation phase and explicit owner authorization.

## 1. Executive summary (what changed from 7.3D.1)
Phase 7.3D.1 left Vega provenance UNRESOLVED. Phase 7.3D.1A **resolves the source identity and Chromium base** using the local read-only `arkmage2/Jade` research clone and independent ChromiumDash verification:
- **Vega is not a standalone repository.** It is `content_shell.exe` built from Chromium `160.0.8166.0` (`2618d6374589d9c37d46949b0d3d19eca029e81a`) with Jade's 26-patch set, staged as `vega.exe`.
- **Upstream repository:** `https://github.com/arkmage2/Jade` (GPL-3.0, owner `arkmage2`), HEAD commit `2de4f2ef6fc30bfd516f862fa65f651ee1e72487`, tag `Public_testing` / Release 1.0.10.
- **License blocker remains:** Jade's patches are **GPL-3.0**; Chromium base is BSD-style 3-clause; third-party, proprietary codec, Widevine CDM, and excluded-binary licenses are **UNVERIFIED**. Qualified licensing review is required before any acquisition/build/redistribution.
- **Practical blocker:** Jade upstream explicitly blocks Windows 10/11 and requires HKLM/elevation/Root CA installation patterns incompatible with IE Reborn's per-user, no-admin, no-policy-bypass constraints.

## 2. Verified facts
| Area | Verified fact | Report |
|---|---|---|
| Repository | `arkmage2/Jade`, GPL-3.0, created/pushed 2026-12-20, active (not archived), 42 stars, 2 open issues; HEAD `2de4f2ef6fc30bfd516f862fa65f651ee1e72487`; release `Public_testing` / 1.0.10 (4 MSI assets) | `VEGA_REPOSITORY_IDENTIFICATION_REPORT.md` |
| Chromium base | Branch `8166`, `160.0.8166.0`, commit `2618d6374589d9c37d46949b0d3d19eca029e81a` (independently corroborated by ChromiumDash); declared UA `160.0.8195.44` differs from source revision | `VEGA_CHROMIUM_PROVENANCE_REPORT.md` |
| Embedder | Chromium `content/shell` target `content_shell` (GN `ModernShell_x86`, `ModernShell_x64`, `ModernShell_legacy_x64`) staged as `vega.exe`; not CEF | same |
| Patch set | 26 manifest-pinned repos (1,013 paths in `0001-chromium.patch`; 322 SwiftShader; 252 ANGLE); adds `ModernIEPipeClient`, adblock, loopback, Flash, `jade_legacy_x64`; strips `--no-sandbox`, `--ignore-certificate-errors` and other unsafe/test switches | same |
| Build inputs | depot_tools + gclient, GN + Siso/Ninja, VS ATL `v141_xp` host, WiX 3.14 + SignTool installer; excluded/locally provisioned `wow_helper.exe`, `D3DCompiler_43.dll`, shims, CDMs, signing material | same |
| OS support | Jade supports XP SP3–8.1 / IE7–11 and **explicitly blocks Win10/11**; Chromium 160 official baseline Windows 10+ | same |
| Licenses | Jade `LICENSE` = GPLv3 (also MSI EULA); Chromium root `LICENSE` at exact commit = BSD-style 3-clause; no separate Vega license; GN enables `proprietary_codecs`, `ffmpeg_branding="Chrome"`, `enable_widevine` | `VEGA_LICENSE_AUDIT.md`, `VEGA_THIRD_PARTY_SBOM.md` |
| Extension support | No CRX/Chrome extension subsystem identified in targeted patch/args.gn search; built-in adblock + HKCU Userscripts only (targeted finding, not exhaustive proof) | `VEGA_CHROMIUM_PROVENANCE_REPORT.md`, `VEGA_ALTERNATIVES_COMPARISON.md` |

## 3. Unresolved questions
1. **Qualified licensing review:** GPL-3.0 obligations for a Jade-derived Vega binary and for a combined ReB0rn + Vega distribution (process separation does not automatically avoid combined-work obligations); exact legal boundary for ReB0rn components.
2. **Full third-party SBOM:** licenses of the 25 patched dependency repos at their pinned commits, generated `about:credits`, FFmpeg LGPL/GPL configuration, bundled fonts/assets, proprietary codec patents, Widevine CDM terms.
3. **Excluded binary provenance:** `wow_helper.exe`, `D3DCompiler_43.dll` (Microsoft terms), external runtime shims, signing material.
4. **Exact Chromium branch 8166 toolchain/SDK version** and build reproducibility with excluded inputs unavailable.
5. **Full patch audit:** 1,013 + 322 + 252 patched paths and 25 dependency patches not reviewed line-by-line.
6. **Windows 11 runtime viability:** Jade upstream unsupported/blocked; HKCU-only DocObject/MIME-filter invocation on Win11 **UNVERIFIED**; Phase 7.3C BHO activation remains BLOCKED by IT-managed Defender ASR (Event 1121).
7. **Security equivalence:** upstream explicitly states hardening is a goal, **not** a verified Chromium security equivalence claim.

## 4. ReB0rn compatibility assessment (Phase 7.3D source interfaces — NO interface modifications made)

| Interface | Compatibility with verified Vega | Required changes (documented only; backward compatibility preserved) |
|---|---|---|
| `VegaHost.h` (`HostNavigationRequest`: `tab_id`, `url`, `ticket_id`) | Per-tab renderer map + ticket-gated navigation matches Jade's per-tab Vega + ticketed routing concept; launch guard remains correct | Needs asset-root/working-directory validation and command-line assembly for `vega.exe` (positional URL, `--user-data-dir`, pipe arg, `--lang`); `ticket_id` is stricter than Jade's pipe protocol and remains compatible |
| `VegaProcess.h/.cpp` (`launch`, `poll_exit`, `terminate`, `build_pipe_name`, `build_profile_dir`) | Per-user pipe/profile naming and exit polling align; `launch()` correctly refuses unverified binary and `sandbox_enabled == false` | Must add private DACL/SDDL + integrity label on named pipe, `GetNamedPipeClientProcessId` check against launched PID (Jade uses `Jade_<IE PID>_<nonce>`), startup arg safety, `wow_helper.exe` provisioning for x86 sandbox; implement graceful shutdown via authenticated `Shutdown` message; never add `--no-sandbox` |
| `VegaLifecycle.h` (`RendererState`, `RendererIdentity`, `can_transition`) | State machine fits local process lifecycle | Jade's LCIE tab process changes / ticket-holder bridge imply possible reconnect events; any additions must be additive to preserve source compatibility |
| `HostWindowContract.h` (parent/child HWND, bounds, detach) | Matches Jade `CreateView -> Show -> Embed` reparenting concept | Missing focus/keyboard routing (`IOleInPlaceActiveObject::TranslateAccelerator`), `SetObjectRects`/DPI resize notifications, scroll metrics, close/destruction wiring, and Medium-IL vs Low-IL IE tab UIPI handling |
| `BridgeProtocol.h` (`MsgType`, `validate`, direction rules) | Core set maps to Jade pipe commands (`NAV|`, `BACK`, `FORWARD`, `REFRESH`, `STOP`, `URL|`, `TITLE|`, `POPUP|`, `ERROR|`, `DOWNLOAD|`) | Missing framing/transport (Jade: UTF-8 LF-terminated lines ≤ 16,383 B), OS named pipe/ACL/client identity, live timeout enforcement, scroll metrics, find/print/save, permission prompts, validated localhost download handoff. Renderer-to-host direction rules and no filesystem/registry commands remain correct |

All Phase 7.3D interfaces and source files were **preserved unchanged** in this phase.

## 5. Reasons for the final decision
- **Not `BLOCKED — PROVENANCE UNRESOLVED`:** exact repository, owner, commit, Chromium base, embedder, patch manifest, GN configs, build inputs, and release tag are now verified from a read-only clone plus independent ChromiumDash corroboration.
- **Not `APPROVED FOR FUTURE SOURCE ACQUISITION`:** GPL-3.0 obligations, unresolved third-party/proprietary licenses, excluded binaries, and Win11/HKLM incompatibility prevent unconditional approval.
- **Not `REJECTED — INCOMPATIBLE SOURCE OR LICENSE`:** no final legal determination of incompatibility has been made; Chromium BSD base is permissive, and clean-room concept reuse remains viable. Rejection would be an unsupported legal/architectural conclusion.
- **`CONDITIONALLY APPROVED — LICENSING REVIEW REQUIRED`:** provenance is established for evaluation purposes, but a qualified licensing review and explicit owner decision are mandatory before any source acquisition, build, integration, or distribution.

## 6. Recommendations
1. Obtain qualified licensing review of GPL-3.0 Jade-derived Vega and combined ReB0rn + Vega distribution; generate full SBOM/credits from Chromium `2618d637...` plus Vega GN args before any build.
2. Keep `VegaProcess::launch()` launch guard unchanged; do not download Jade sources, MSI packages, or Vega binaries until separately authorized.
3. If GPL-3.0 or Win11 incompatibility is unacceptable, evaluate the documented BSD-style alternatives (`VEGA_ALTERNATIVES_COMPARISON.md`: official Chromium Content Shell, CEF 156, or clean-room ReB0rn integration) via an explicit owner decision — **no silent substitution**.
4. Keep Phase 7.3C activation and Phase 7.3E on hold; resolve Defender ASR blocker and C2 genuine-IE GUI verification separately.

## 7. Compliance confirmation
- `IE-Reborn/Original/` untouched; C2 and C3 untouched; Phase 7.3D source preserved.
- No Vega/Jade source archive or binary downloaded; no Jade GPL-3.0 code copied; no unverified Chromium binary redistributed.
- No registry writes, no HKLM, no admin elevation, no Protected Mode bypass, no sandbox disable, no school-policy bypass.
- No renderer launched; no genuine IE embedding claimed; Phase 7.3E not started.

## 8. Reports produced in this phase (all under `Development/Phase73/reports/`)
`VEGA_REPOSITORY_IDENTIFICATION_REPORT.md` (updated), `VEGA_CHROMIUM_PROVENANCE_REPORT.md`, `VEGA_LICENSE_AUDIT.md`, `VEGA_THIRD_PARTY_SBOM.md`, `VEGA_REDISTRIBUTION_ASSESSMENT.md`, `VEGA_ALTERNATIVES_COMPARISON.md`, `PHASE_7_3D1A_FINAL_REPORT.md`. Findings appended to `PHASE_7_3_FINAL_REPORT.md` (section 24; sections 1–23 preserved).
