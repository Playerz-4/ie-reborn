# ReB0rn Renderer Architecture Comparison (Phase 7.3D.1B)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — no interface changes, no renderer build/launch

## 1. Comparison table

| Requirement | Official Content Shell (A) | Clean-room ReB0rn embedder (B) | Jade/Vega (C) |
|---|---|---|---|
| Windows 11 renderer runtime | **FEASIBLE/EXPECTED** (Chromium Windows 10+ docs). Not built/tested. | **FEASIBLE/EXPECTED** (Chromium/CEF Win10+ baseline; CEF 156 already staged). Not launched in this phase. | **KNOWN BLOCKER** (Jade explicitly blocks Win10/11; unsupported). |
| Per-user installation | **FEASIBLE** if ReB0rn packages/copies under `%LOCALAPPDATA%` with no installer hooks. | **FEASIBLE** by design (project-owned packaging). | **INCOMPATIBLE** upstream (HKLM MSI, admin, Root CA, Elevation Policy, machine-wide install patterns). |
| GPL-3.0 dependency | **NO** (Chromium BSD-style root license; third-party notices still required). | **NO** if no Jade code copied and BSD-licensed base selected (Chromium/CEF). | **YES** (Jade GPL-3.0 patches/repo; derivative distribution obligations unresolved). |
| Chromium sandbox | **YES** (normal Chromium multi-process sandbox; must keep enabled). | **REQUIRED/YES** (must preserve sandbox bootstrap). | **PARTIALLY EVIDENCED** (patch strips unsafe switches) but unverified runtime; upstream hardening not certified. |
| IE ActiveX embedding | **UNRESOLVED**. Renderer can run, but IE DocObject/BHO hosting on Win11 unproven/blocked. | **UNRESOLVED** same hosting blocker; best architectural fit because ReB0rn controls protocol/window contract. | **DESIGNED FOR IT** conceptually (BHO+MIME filter+DocObject), but Win11 unsupported and project-policy incompatible. |
| Genuine CRX extension support | **NO** (not in content shell). | **NOT AVAILABLE now; POSSIBLE LONG-TERM** with major `//extensions` integration (WIP upstream direction). | **NO** (no CRX/extension subsystem found; Userscripts/adblock only). |
| Redistribution | **AUDIT REQUIRED** (Chromium BSD + third-party credits/SBOM; codecs/CDM/patents). | **AUDIT REQUIRED** (same class; cleaner if CEF BSD artifacts used). | **LEGAL REVIEW REQUIRED / NOT APPROVED** (GPL-3.0 + third-party + codecs/CDM + excluded binaries). |
| Build complexity | **VERY HIGH** (full Chromium checkout/build; infra gap on this machine). | **HIGH** (custom embedder code) but can start from prebuilt CEF 156 to reduce build risk. | **VERY HIGH** (26 patches, pinned old Chromium, excluded binaries, v141_xp/WiX/signing, unmaintained target). |
| Fit with existing ReB0rn interfaces | **MEDIUM** (process/pipe possible; needs custom protocol/window wiring). | **BEST** (`VegaHost/Process/Lifecycle/BridgeProtocol/HostWindowContract` already model this). | **MEDIUM conceptually**, but policy/license/Win11 blockers dominate. |
| Security/policy compliance | **GOOD** if per-user packaged and sandbox on. | **GOOD** by design. | **POOR** for this project (HKLM/admin/Root CA/Elevation Policy/Win10-11 block). |

## 2. Interface fit detail (no interface changes)

- `VegaConfig`: all options can supply binary/profile/pipe/session/sandbox config.
- `VegaProcess`: A/B fit naturally as external process with pipe/profile args; C would also fit but is not eligible.
- `VegaLifecycle`: renderer-agnostic.
- `VegaHost` / `HostNavigationRequest`: ticket-gated navigation is compatible with A/B custom bridge; C used a different internal scheme but ReB0rn already owns the host-side contract.
- `HostWindowContract`: parent/child HWND/bounds/detach fits all external-process child-window models; needs future focus/accelerator wiring (additive).
- `BridgeProtocol`: ReB0rn-owned minimal command set; A/B can implement it; C's Jade pipe protocol differs, so C would require adapter work *and* carries GPL/policy blockers.

## 3. Distinguishing facts / estimates / unresolved

- **Facts:** Jade/Vega identity, GPL-3.0, Win10/11 blocked, HKLM/Root CA installer behavior; Chromium docs Windows 10+ and build requirements; Content Shell is a reference embedder; CEF 156 is BSD and already staged/compiled in C2; `//extensions` embedder migration is ongoing but incomplete.
- **Estimates:** per-user packaging feasibility for A/B; clean-room embedder implementation effort; extension-runtime effort.
- **Unresolved:** Win11 genuine IE DocObject/BHO activation; full Chromium/CEF third-party SBOM for chosen build; extension runtime completeness/timeline; branch-8166-specific toolchain; actual renderer launch behavior.

## 4. Best-fit conclusion

**Option B (clean-room ReB0rn embedder) is the best architectural fit** for existing interfaces and project constraints, preferably bootstrapped on an already-available BSD-licensed Chromium embedder baseline (CEF 156) rather than a from-scratch Chromium source build. Option A is viable as the upstream source family but too heavy as "build raw Content Shell from Chromium" on current infra. Option C is incompatible.
