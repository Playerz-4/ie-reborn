# Renderer Alternatives Comparison (Phase 7.3D.1A)

**Date:** 2026-12-23  
**Scope:** Evaluation requested for the case where Vega's provenance cannot be resolved or its licensing is unacceptable. **Vega is NOT silently replaced** — any renderer change requires a separate owner decision and implementation phase.

## 1. Candidate summary

| Candidate | Identity / basis | Verified license posture |
|---|---|---|
| **A. Jade/Vega (current proposal)** | `arkmage2/Jade` @ `2de4f2ef...`, Chromium `160.0.8166.0` @ `2618d637...` + 26 GPL-3.0 patches -> `content_shell.exe` as `vega.exe` | Chromium BSD-3-Clause base + **GPL-3.0 Jade patches** + unresolved third-party/proprietary codec/CDM terms |
| **B. Official Chromium Content Shell** | Unpatched Chromium `content/shell` from official source (e.g. pinned branch 8166 or newer) | Chromium BSD-style 3-clause root + Chromium third-party notices; no GPL-3.0 Jade layer |
| **C. Properly licensed Chromium embedder (CEF 156)** | Local `Development/cef`: CEF `156.0.35+gee5e2fa+chromium-156.0.8078.149` x86+x64, BSD-3-Clause `LICENSE.txt`, `CREDITS.html` | BSD-3-Clause + Chromium third-party credits; already staged and used by C2 companion |
| **D. Clean-room ReB0rn integration** | ReB0rn-authored BHO/Router/Tickets/DocObject/Host + a BSD-licensed renderer (B or C) with no Jade code | Project-owned code + chosen BSD renderer's notices; no GPL-3.0 copyleft from Jade |

## 2. Detailed comparison

| Criterion | A. Jade/Vega | B. Official Chromium Content Shell | C. CEF 156 embedder | D. Clean-room ReB0rn integration |
|---|---|---|---|---|
| **Licensing** | GPL-3.0 patches + Chromium BSD + unresolved third-party/codec/CDM; qualified review required | Chromium BSD-3-Clause + third-party notices; no GPL-3.0 Jade layer; codec/CDM still require review | BSD-3-Clause (`LICENSE.txt` verified locally) + `CREDITS.html`; proprietary codec/CDM considerations remain | Depends on chosen renderer (B or C); ReB0rn code remains project-owned |
| **Extension / CRX support** | None verified (built-in adblock + HKCU Userscripts only; no CRX subsystem found in targeted search) | `content_shell` is a test embedder; no Chrome extension/CRX subsystem | **Limited/UNVERIFIED**: Chrome extension API only with Chrome-style CEF windows; Alloy-style external child HWND (C2) does not provide full CRX API; `CefRegisterExtension()` is V8 JS binding, not CRX | Same as chosen renderer; full CRX parity would need separate design (potentially Chrome-style host) |
| **Embedding capabilities** | Designed for IE DocObject: named-pipe protocol, child-window reparenting, travel commands, download loopback | Generic `content_shell` window; **no IE DocObject/BHO/MIME-filter integration** — full host adapter must be authored from scratch | Mature embedder API (`CefBrowser`, lifecycle, load handlers, downloads, DevTools, sandbox bootstrap); C2 uses owned external overlay child HWND, **not** IE-hosted DocObject | ReB0rn-authored DocObject/Host adapter against CEF or Content Shell; no proven Win11 IE DocObject hosting yet |
| **Windows compatibility** | Upstream Jade supports XP SP3–8.1 and **explicitly blocks Win10/11**; Vega NT5/legacy backport unverified on Win11 | Chromium 160 branch official baseline Windows 10+; Win11 supported by Chromium 160 generally, but exact toolchain for branch 8166 UNVERIFIED; no IE integration | CEF 156 documented deployment **Windows 10+**; x86+x64 packages verified locally; Win11-compatible baseline; C2 frame launched via COM | Same as underlying renderer; IE frame on Win11 is a retired compatibility surface |
| **Build complexity** | **Very high**: depot_tools, 26-repo pinned checkout, 26 patches, GN + Siso, v141_xp host/MSI, excluded `wow_helper.exe` + `D3DCompiler_43.dll`, signing material | **Very high**: full Chromium checkout + toolchain (~100 GB disk, VS, SDK, Ninja/Siso) + authoring custom IE host + pipe/embedding bridge | **High, prebuilt binaries available** (~250–294 MB/arch staged locally); no Chromium source build required; C2 CMake/compile pipeline already validated x86+x64 in CI | High (COM/DocObject, IPC, window, sandbox) but avoids maintaining Chromium patches |
| **Security maintenance** | Upstream experimental; explicitly **not** certified to current Chromium security guarantees; static pinned 2026-12 base; legacy OS backports increase exposure; unsafe switches stripped by patch (verified) | Tracks Chromium upstream security releases if maintained; `content_shell` lacks full browser security UI/policy stack; must keep sandbox on | Vendor-provided CEF updates track Chromium; sandbox via `bootstrap.exe` + `sandbox_info` (no `--no-sandbox`); C2 build enforces this | Inherits chosen renderer's security cadence; ReB0rn adds per-user ACL/IPC/ticket isolation; must preserve sandbox |
| **Redistribution requirements** | GPL-3.0 Corresponding Source + notices + third-party/codec/CDM + excluded-binary terms; **NOT approved** | Chromium BSD notice reproduction in source/binary + third-party credits + codec/CDM review | CEF BSD notice reproduction + `CREDITS.html` + codec/CDM review; no GPL-3.0 copyleft from CEF | Same as chosen renderer; no Jade GPL-3.0 source |
| **Fit with IE Reborn constraints** (HKCU-only, no admin/HKLM, no sandbox disable, no policy bypass) | **Poor**: upstream requires HKLM/Elevation Policy/Root CA; GPL-3.0; Win10/11 blocked | Technically feasible if clean-room HKCU host works (UNVERIFIED); high build cost | **Best current fit**: already in C2, HKCU/no-registration path, sandbox preserved; but overlay not DocObject | **Recommended if owner approves moving away from Vega**; preserves approved architecture while avoiding GPL-3.0 |

## 3. Evidence basis and limits
- A: `VEGA_REPOSITORY_IDENTIFICATION_REPORT.md`, `VEGA_CHROMIUM_PROVENANCE_REPORT.md`, `VEGA_LICENSE_AUDIT.md`, `VEGA_THIRD_PARTY_SBOM.md`.
- B: official Chromium `windows_build_instructions.md` (Windows 10+, VS 2026 >= 18.0 on current main) and Chromium `LICENSE` at `2618d637...`; branch-8166-specific toolchain **UNVERIFIED**.
- C: local `Development/cef/x64/cef_version.json`, `LICENSE.txt`, `CREDITS.html`, `README.txt`; `Documentation/PHASE6-ARCHITECTURE-DECISION.md` §6; C2 CI compile/package PASS (run `51281424269`).
- D: `Development/Phase73/src/vega_host/*`, `src/bridge/BridgeProtocol.h`, `src/activex/HostWindowContract.h`; Phase 7.3D reports.

## 4. Non-replacement statement
No existing Phase 7.3D source, C2 artifact, C3 artifact, or `Original/` file was modified. `VegaProcess::launch()` still refuses unverified binaries. The approved architecture (`Genuine IE -> ReB0rn BHO -> Navigation Router -> Navigation Tickets -> ActiveX DocObject -> ReB0rn Vega Host -> Vega Chromium Renderer -> ReB0rn Bridge`) is preserved; selecting an alternative renderer is a **future owner decision**, not an implicit substitution.
