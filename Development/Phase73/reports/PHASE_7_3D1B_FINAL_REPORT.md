# Phase 7.3D.1B Final Report — Windows Compatibility and Clean-Room Renderer Feasibility

**Date:** 2026-12-23  
**Phase type:** Investigation and documentation only  
**Final recommendation:** `CLEAN_ROOM_REBORN_EMBEDDER_RECOMMENDED`

> This recommendation does **not** authorize downloading, building, integrating, or launching any renderer. It does **not** mark Vega approved. It does **not** begin Phase 7.3E or 7.3F.

## 1. Objective result

IE Reborn can most realistically obtain a legally distributable, Windows 11-compatible, per-user, sandbox-preserving renderer path by using a **clean-room ReB0rn embedder** (ReB0rn-owned host/bridge/window code, no Jade GPL-3.0 code) on top of an official BSD-licensed Chromium embedding base. The existing Phase 7.3D interfaces already model this shape.

## 2. Verified facts

- Vega identity/provenance (Phase 7.3D.1A): Chromium `160.0.8166.0` (`2618d637...`, branch 8166) + Jade (`arkmage2/Jade` `2de4f2ef...`, GPL-3.0) 26-patch Content Shell build.
- Jade/Vega upstream blocks Windows 10/11 and uses HKLM/admin/Root-CA/Low-Rights-Elevation-Policy installer behavior incompatible with IE Reborn constraints.
- Chromium Windows build baseline (current official docs): Windows 10+, VS 2026 (>=18.0.0), Windows 11 SDK 10.0.28000.2270, SDK Debugging Tools >=10.0.26100.3323, depot_tools, GN+Siso/Ninja, ~100GB NTFS, >=8GB RAM.
- Content Shell is a reference/test embedder of Content API, not a turnkey embeddable product/extension runtime.
- CEF 156.0.35 (BSD-3-Clause, local x86/x64 packages present) is a working per-user/sandbox-bootstrapped Chromium embedder baseline already used by C2 (CI compile PASS x86/x64).
- Genuine IE desktop app is retired/unsupported on Windows 11 (Microsoft posture recorded in project docs); COM-launched IE frame was observed as residual compatibility surface. Edge IE Mode is not acceptable proof.
- Phase 7.3C BHO/DocObject runtime activation remains blocked (no HKCU registry write authorization; Defender ASR Event 1121 blocked `Phase73RegTest.exe`).

## 3. Technical estimates

- A clean-room embedder using Content API/CEF and ReB0rn's existing `VegaHost`/`VegaProcess`/`VegaLifecycle`/`BridgeProtocol`/`HostWindowContract` is technically realistic but high effort.
- Per-user packaging under `%LOCALAPPDATA%\IE-Reborn` with HKCU-only registration (where separately authorized) is feasible for A/B.
- Full Chromium source build is impractical on current infrastructure (no local MSVC; Chromium too large/heavy for normal CI); using prebuilt BSD CEF binaries reduces build risk.
- Genuine Chrome-compatible CRX MV2/MV3 runtime is a major future project; `//extensions` embedder migration is active upstream but not turnkey.

## 4. Unresolved questions

- Can genuine IE on this Windows 11 machine host a custom DocObject/BHO path under current IT/ASR/Protected Mode conditions? (UNRESOLVED/BLOCKED)
- Exact branch-8166 toolchain and reproducible build inputs for Chromium 160.0.8166.0.
- Full third-party SBOM/credits, codec patent policy, and Widevine terms for any selected renderer distribution.
- OS named-pipe ACL/PID-auth implementation details and real child-window focus/accelerator behavior in IE.
- Whether CEF 156 or a newer CEF/Chromium base is the right long-term BSD baseline (needs separate evaluation).

## 5. Why not the other options

- **Official Content Shell alone:** good upstream source/base, but as a raw build target it is too heavy on current infra and still requires ReB0rn-owned embedding/bridge/packaging work. It is better treated as reference/source family than as the immediate deliverable.
- **Jade/Vega:** provenance identified but **not approvable** under constraints (GPL-3.0, Win10/11 blocked, HKLM/admin/Root-CA/Elevation-Policy installer, unresolved third-party/codec/CDM, maintenance burden). No security/policy bypass to force compatibility.
- **ALL_APPROACHES_BLOCKED / MORE_RESEARCH_REQUIRED:** not selected because a compliant architectural direction exists (clean-room + BSD embedder base). The remaining blockers are specific (licensing/SBOM, IE Win11 hosting activation evidence, build baseline selection), not total impossibility.

## 6. Constraint compliance confirmation

- `IE-Reborn/Original/` untouched; C2/C3 untouched; Phase 7.3D source preserved.
- No Chromium/Jade/Vega download, build, install, integration, or launch.
- No registry modifications. No HKLM. No admin elevation. No Protected Mode bypass. No sandbox disable.
- No Jade GPL-3.0 code copied.
- Vega launch guard unchanged.
- Phase 7.3E and extension-runtime implementation not started.

## 7. Reports produced (`Development/Phase73/reports/`)
- `CHROMIUM_CONTENT_SHELL_FEASIBILITY.md`
- `REBORN_CLEAN_ROOM_EMBEDDER_REPORT.md`
- `JADE_VEGA_COMPATIBILITY_REPORT.md`
- `WINDOWS_11_COMPATIBILITY_REPORT.md`
- `PER_USER_RENDERER_FEASIBILITY.md`
- `CHROMIUM_EXTENSION_RUNTIME_FEASIBILITY.md`
- `REBORN_RENDERER_ARCHITECTURE_COMPARISON.md`
- `PHASE_7_3D1B_FINAL_REPORT.md`

Section 25 appended to `PHASE_7_3_FINAL_REPORT.md` (sections 1–24 preserved).
