# Vega License Audit (Phase 7.3D.1A)

**Date:** 2026-12-23  
**Status:** GPL-3.0 CONFLICT / OBLIGATIONS IDENTIFIED — **QUALIFIED LICENSING REVIEW RECOMMENDED**  
**Notice:** This is a source-level license inventory and risk assessment, **not legal advice** and **not a legal conclusion**.

## 1. Applicable licenses (VERIFIED vs UNVERIFIED)

| Layer | License | Verification | Notes |
|---|---|---|---|
| **Jade repository** (`arkmage2/Jade` @ `2de4f2ef...`) | **GNU GPL-3.0** | `LICENSE` (35,823 B, verbatim GPLv3 text) + GitHub API `license.spdx_id = GPL-3.0` + `installer/License.rtf` (GPLv3 embedded as MSI EULA) | Covers Jade's `host/`, `installer/`, and `patches/` source (including the 26 Chromium patch files) |
| **Vega's own license** | **No separate Vega license file exists in the Jade repository** | Recursive search for `LICENSE*` found only root `LICENSE` and `installer/License.rtf` | Vega is a build product: Jade's GPL-3.0 patches applied to Chromium `content_shell`; no independent license grant was found |
| **Chromium base** (`2618d637...`) | **BSD-style 3-clause** ("Copyright 2015 The Chromium Authors") | Official `https://chromium.googlesource.com/chromium/src/+/2618d637.../LICENSE` retrieved and decoded | Requires retention of copyright notice, conditions, disclaimer in source and binary distributions; author names cannot be used for endorsement |
| **Content Shell** | Part of Chromium source tree under the same Chromium BSD-style license | `content/shell` lives in the Chromium checkout; no separate license file identified for it | Not a separately licensed component |
| **Chromium third-party licenses** | Mixed: BSD, MIT, Apache-2.0, MPL 1.1/GPL 2.0/LGPL 2.1, LGPL 2.1+, and in some configurations GPLv2/GPLv3 components | Local CEF `Development/cef/x64/Release/CREDITS.html` confirms such a mixed inventory exists in the Chromium/CEF ecosystem (e.g. FFmpeg optional GPL parts, Autoconf GPL exception, smbclient GPLv3) | **Exact license inventory for Chromium 160.0.8166.0 / Vega is UNVERIFIED** (requires building/generating `about:credits` from the pinned checkout; not downloaded) |
| **Bundled assets, fonts, codecs, CDMs** | **UNRESOLVED** | `patches/gn/*/args.gn`: `proprietary_codecs = true`, `ffmpeg_branding = "Chrome"`, `enable_widevine = true`, `enable_library_cdms = true`; README mentions optional manifest-validated Widevine CDM discovery and Chromium locales/fonts | Proprietary codecs (H.264/AAC) carry patent/licensing considerations; Widevine CDM is subject to separate Google terms; exact bundled font/codec/CDM notices for Vega **UNVERIFIED** |
| **Excluded binary inputs** | **UNRESOLVED** | `MANIFEST.md`: `D3DCompiler_43.dll` (Microsoft component), `wow_helper.exe` (Chromium patch source), external runtime shims, licensed CDMs | Must not be redistributed without verifying their individual terms |

## 2. Answers to the required licensing questions (qualified, non-legal conclusions)

1. **Can Vega be used privately?**  
   Under GPL-3.0, private/internal use without conveying the work generally does not trigger GPL distribution obligations for the user; Chromium's BSD-style license also permits private use. However, Jade's patches are GPL-3.0 and Vega's exact third-party/proprietary codec and CDM terms are unresolved, so **private use is plausible but not certified**; no binary has been built or run.

2. **Can Vega be modified?**  
   Yes from a technical standpoint, and GPL-3.0 explicitly permits modification; modified GPL-3.0 versions remain subject to GPL-3.0 when conveyed. Chromium BSD-style code permits modification with notice retention. Third-party components may impose additional constraints. **Qualified review required before modifying any Jade patch or Vega source.**

3. **Can Vega be redistributed?**  
   **NOT under current unresolved conditions.** Redistribution of a GPL-3.0-derived Vega build would trigger GPL-3.0 obligations (license text, notices, corresponding source offer), plus Chromium BSD notices, third-party credits, and any proprietary codec/CDM restrictions. Excluded binaries (`D3DCompiler_43.dll`, `wow_helper.exe`, shims, CDMs) have unverified redistribution terms. The upstream Jade MSI installer also installs a self-signed Root CA and TrustedPublisher entry — a security/redistribution concern that IE Reborn must **not** replicate.

4. **Is source publication required?**  
   For conveying a derivative of GPL-3.0 Jade code, GPL-3.0 requires offering the **Corresponding Source** of the covered work under GPL-3.0 terms (with the usual build-system/auxiliary-file requirements). Whether that extends to specific ReB0rn components outside the GPL-covered work depends on how tightly the works are combined — **a legal boundary question requiring qualified review**. Chromium's BSD-style license requires notice reproduction in source/binary distributions, not source publication.

5. **Do GPL-3.0 obligations affect the proposed integration?**  
   **YES — materially.** Even though Phase 7.3D's `VegaHost` launches Vega as a separate process over named-pipe IPC and ReB0rn has copied **zero** Jade source, using Jade's GPL-3.0 Chromium patches (`0001-chromium.patch`, 25 dependency patches) to produce a Vega binary would make the resulting renderer a GPL-3.0-derived work. Combining that binary with ReB0rn into a single distributed product may create GPL-3.0 compliance obligations for the combined distribution; separation by process boundary does **not** automatically eliminate those obligations. No legal conclusion is asserted; qualified review is required.

6. **Can the project be distributed as part of IE Reborn?**  
   **NOT at this time.** Blockers: (a) GPL-3.0 obligations and unresolved legal boundary; (b) unverified third-party/proprietary codec/CDM licensing; (c) excluded binaries with unknown terms; (d) Jade upstream explicitly blocks Windows 10/11 while IE Reborn targets Windows 11; (e) Jade's installer uses HKLM/elevation/Root CA behavior forbidden by IE Reborn policy.

## 3. Clean-room boundary (what IE Reborn has done so far)
- No Jade GPL-3.0 source copied: verified by `Documentation/JADE-RESEARCH.md` §7 and `PHASE_7_3D_IMPLEMENTATION_REPORT.md`; Phase 7.3D's `VegaHost`, `VegaProcess`, `BridgeProtocol`, and `HostWindowContract` are ReB0rn-authored concepts.
- Concept-level reuse only (BHO/DocObject architecture, ticketed navigation, named-pipe command schema) — ideas are not copyright-protected expression, but specific code/patch text must not be copied without a licensing decision.
- Phase 7.3D launch guard remains intact; no Vega binary was downloaded, built, or launched.

## 4. Recommendation
Obtain a **qualified licensing review** (or explicit owner licensing decision) covering: GPL-3.0 obligations for Jade-derived Vega binaries and the ReB0rn+Vega combined distribution; Chromium 160.0.8166.0 third-party license generation (`about:credits` / SBOM from the pinned checkout); proprietary codec and Widevine CDM terms; and excluded binary inputs. Until resolved, do **not** acquire, build, integrate, or distribute Jade/Vega.
