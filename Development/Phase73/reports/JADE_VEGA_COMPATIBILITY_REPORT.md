# Jade/Vega Compatibility Report (Phase 7.3D.1B)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — no Jade/Vega download, build, launch, or code copy

## 1. Verified identity (from Phase 7.3D.1A)

- Vega = Chromium `160.0.8166.0` (`2618d6374589d9c37d46949b0d3d19eca029e81a`, branch 8166) `content_shell` patched by `arkmage2/Jade` (GPL-3.0), staged as `vega.exe`.
- Jade repo: `https://github.com/arkmage2/Jade`, commit `2de4f2ef6fc30bfd516f862fa65f651ee1e72487`, tag `Public_testing` (Release 1.0.10). 26 patches / 26 pinned repos.

## 2. Windows 11 compatibility

| Question | Finding | Evidence |
|---|---|---|
| Renderer/runtime target OS (upstream) | XP SP3–8.1 / IE7–IE11 Desktop IE only; Windows 10/11 **explicitly unsupported and blocked by installer** | VERIFIED — Jade README + `installer/src/Jade.wxs` (`VersionNT < 604`) + native gate in `installer/src/JadeInstallerCA.cpp` |
| Can IE Reborn bypass this block? | **No.** Bypassing would violate "no security checks removed to force compatibility" and would still leave runtime unverified/unsupported | Policy constraint |
| Chromium 160 base OS baseline | Chromium Windows builds target Windows 10+ on current docs; branch 8166-specific runtime support on Win11 UNVERIFIED | PARTIALLY VERIFIED / UNRESOLVED |
| Practical Win11 verdict | **Incompatible as-is for IE Reborn's Windows 11 target** | VERIFIED (upstream block) |

## 3. Installation / policy compatibility

| Requirement | Jade/Vega reality | Verdict |
|---|---|---|
| Per-user only / HKCU-only | Jade installer/registration uses **HKLM** COM/MIME/Protocol/PreApproved/BHO and Low Rights Elevation Policy; HKCU touched only for limited flags/settings | **INCOMPATIBLE** |
| No admin elevation | MSI/custom actions require elevated install context | **INCOMPATIBLE** |
| No machine-wide install | MSI installs system-wide payloads/registrations | **INCOMPATIBLE** |
| No security policy modifications | Installs self-signed Root CA & TrustedPublisher cert; writes Elevation Policy entries | **INCOMPATIBLE / HIGH RISK** |
| No Protected Mode bypass | Elevation Policy / Protected Mode handling present | **INCOMPATIBLE with project constraints** |

## 4. Licensing / redistribution

- Jade is **GPL-3.0** (LICENSE + MSI EULA). Vega has no separate license; it is a Jade-patched Chromium build product.
- Chromium root is BSD-style 3-clause, but combined work with GPL-3.0 patches triggers GPL obligations for distribution of the derivative.
- Third-party/codec/CDM/excluded-binary licenses unresolved (proprietary codecs, FFmpeg `Chrome` branding, Widevine enabled, `D3DCompiler_43.dll`, `wow_helper.exe`, shims, signing material).
- **Redistribution:** NOT APPROVED (Phase 7.3D.1A).

## 5. Technical/maintenance concerns

| Concern | Evidence |
|---|---|
| Patch maintenance | 26 patches, 1,013-path Chromium patch + 322-path SwiftShader + 252-path ANGLE; pinned to old moving target (160.0.8166.0 canary snapshot) | VERIFIED |
| Build reproducibility | Requires exact Chromium checkout, depot_tools, VS/SDK matching pinned tree, v141_xp host, WiX 3.14, excluded binaries, signing material; "source export cannot produce signed release on its own" | VERIFIED |
| Security maintenance | Upstream says hardening is a goal, **not verified security equivalence**; experimental release | VERIFIED |
| Extension support | No CRX/Chrome extension subsystem found in targeted inspection; built-in adblock + HKCU Userscripts only | VERIFIED (targeted) |
| IE embedding design fit | Conceptually designed for IE BHO+MIME filter+DocObject+named pipe (`ModernIEPipeClient`) — relevant architecture reference only | VERIFIED |
| Sandbox | Patch strips `--no-sandbox`/`--disable-gpu-sandbox` switches from command line (hardening direction) but full sandbox/runtime behavior unverified by execution | PARTIALLY VERIFIED |

## 6. Verdict

Jade/Vega is **technically informative but project-incompatible** under current constraints: GPL-3.0, Win10/11 blocked, HKLM/admin/Root-CA/Elevation-Policy installer, unresolved third-party licensing, and high maintenance burden. It may be used only as a conceptual reference (no code copy) unless a separate licensing decision and a full constraint re-evaluation occur.
