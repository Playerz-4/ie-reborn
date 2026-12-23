# Vega Redistribution Assessment (Phase 7.3D.1A)

**Date:** 2026-12-23  
**Status:** NOT APPROVED FOR REDISTRIBUTION — GPL-3.0 AND THIRD-PARTY OBLIGATIONS UNRESOLVED  
**Notice:** Risk assessment based on source-level evidence; **not legal advice**.

## 1. What would be redistributed if Vega were adopted

A Vega build is **not** a standalone binary: it consists of Chromium `160.0.8166.0` (`content_shell.exe`, staged as `vega.exe`) with Jade's 26 GPL-3.0 patches plus Chromium runtime assets (`icudtl.dat`, `.pak` resources, locales, SwiftShader/ANGLE/Vulkan libraries, PDFium, codecs), optional Widevine CDM, and locally provisioned excluded binaries (`wow_helper.exe`, `D3DCompiler_43.dll`). Jade's upstream release is a WiX MSI (`Public_testing` / Release 1.0.10) that also installs HKLM COM/MIME/PreApproved/Elevation Policy entries and a **self-signed Root CA & TrustedPublisher** certificate — all explicitly forbidden by IE Reborn's constraints and **not** to be replicated.

## 2. Redistribution scenarios

| Scenario | Assessment | Key obligations / blockers |
|---|---|---|
| Local private evaluation (no conveyance) | Plausible under GPL-3.0 / BSD-3-Clause, **but not performed or approved in this phase** | Still requires verified provenance, licensing decision, sandbox preservation; no security policy bypass |
| Source acquisition / local build (no distribution) | **CONDITIONAL** — requires separate owner authorization | GPL-3.0 source handling rules; 26-patch checkout + excluded binaries; Windows 10+/VS toolchain gap; Windows 11 target mismatch |
| Redistribution of Vega binary (standalone or with IE Reborn) | **BLOCKED / NOT APPROVED** | GPL-3.0 Corresponding Source offer, GPL-3.0 license text and notices; Chromium BSD-3-Clause notices; full third-party `about:credits`/SBOM; FFmpeg/LGPL/GPL configuration; proprietary codec patents; Widevine CDM terms; `D3DCompiler_43.dll` Microsoft terms |
| Distribution as part of IE Reborn combined product | **BLOCKED / QUALIFIED REVIEW REQUIRED** | Process separation does not automatically avoid GPL-3.0 combined-work/source obligations; qualified licensing review required to determine the exact boundary |

## 3. Specific redistribution risks (VERIFIED evidence)

1. **GPL-3.0 propagation from Jade patches:** `arkmage2/Jade/LICENSE` is GPLv3, embedded as MSI EULA in `installer/License.rtf`; `0001-chromium.patch` (1,013 paths) + 25 dependency patches are GPL-3.0-covered Jade source. A Vega binary built from those patches is a GPL-3.0-derived work.
2. **Chromium BSD-style notices:** Verified at exact base commit `2618d637...` — source/binary redistributions must reproduce the copyright notice, conditions, and disclaimer, and must not use The Chromium Authors' names for endorsement.
3. **Unresolved third-party licensing:** 25 patched dependency repos' licenses are **UNVERIFIED** at their pinned commits; local CEF `CREDITS.html` demonstrates Chromium distributions include BSD/MIT/Apache-2.0/MPL/LGPL/GPL components (including optional FFmpeg GPL configurations). Full license audit requires generating credits from the pinned checkout.
4. **Proprietary codecs and CDM:** `args.gn` sets `proprietary_codecs = true`, `ffmpeg_branding = "Chrome"`, `enable_widevine = true`, `enable_library_cdms = true`; Widevine CDM is separately licensed, and H.264/AAC implicate patent licenses. No license grant verified.
5. **Excluded/locally provisioned binaries:** `sandbox/win/wow_helper/wow_helper.exe`, `third_party/angle/modernie_d3d/{x86,x64}/D3DCompiler_43.dll`, external runtime shims, signing material, and CDMs are outside the Jade source export; redistribution rights are **UNVERIFIED**.
6. **Security/policy conflict:** Jade's upstream MSI installs a self-signed Root CA and TrustedPublisher entry, uses HKLM COM registration, PreApproved entries, and Low Rights Elevation Policy. IE Reborn forbids HKLM, admin elevation, Protected Mode bypass, and school-policy bypass — so the upstream packaging path cannot be used.
7. **Windows 11 incompatibility:** Jade upstream explicitly blocks Win10/11; its patched NT5/legacy backport does not establish Win11 compatibility. Distributing a Vega-based product targeting Win11 would be unsupported upstream and unverified.

## 4. Relationship to current IE Reborn artifacts
- **Phase 7.3D:** ReB0rn-authored source only (`VegaHost`, `VegaProcess`, `BridgeProtocol`, `HostWindowContract`, config/lifecycle); zero Jade code copied; `VegaProcess::launch()` refuses any unverified binary. No licensing exposure from Vega yet.
- **C2 companion:** Uses separately obtained CEF 156.0.35 (BSD-3-Clause + `CREDITS.html`), not Vega; its distribution obligations are separate and already documented in Phase 7.2/7.3 materials.

## 5. Required gates before any redistribution
1. Qualified licensing review of GPL-3.0 obligations for Jade-derived Vega binaries and the combined ReB0rn + Vega distribution.
2. Full dependency SBOM/license texts generated from Chromium `2618d637...` + Vega GN args, including FFmpeg/codec/CDM determinations.
3. Verified provenance and redistribution terms for excluded binary inputs.
4. Confirmation of Windows 11 compatibility and HKCU-only, sandbox-preserving installation without modifying Windows security policy.

**Conclusion:** Vega is **NOT approved for redistribution** as part of IE Reborn. Prefer clean-room or properly licensed BSD-style embedder alternatives unless the owner explicitly accepts GPL-3.0 and completes the licensing review.
