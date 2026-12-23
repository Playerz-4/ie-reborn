# Renderer Build and CI Feasibility (Phase 7.3D.2)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY

## Existing CI evidence

- `build-phase73-foundation.yml`: builds Phase73 CMake targets on `windows-latest` (x86/x64), runs `Phase73HostTests.exe`, verifies DLL exports. No registration. VERIFIED.
- `build-companion.yml`: downloads official CEF 156 standard binary distribution from Spotify CDN, verifies SHA256, configures with CMake + `CEF_ROOT`, builds Release with `USE_SANDBOX=ON`, verifies PE/exports/runtime/SHA256, uploads artifacts. VERIFIED.

## Comparison

| Item | CEF 156 | Newer CEF (160/8195 candidate) | Direct Chromium Content API |
|---|---|---|---|
| Build inputs | Prebuilt CEF binary distribution + local CMake project. | Same. | Full Chromium source checkout + depot_tools + GN/Siso. |
| Windows toolchain | VS2022/MSVC on GitHub runner sufficient (uses prebuilt CEF). | Same. | VS 2026 + Win11 SDK + Debugging Tools + large disk/RAM. |
| CI runtime/storage | Moderate (download ~100s MB archive per arch, compile wrapper/app). VERIFIED feasible. | Moderate. | Very high/impractical on standard hosted runners. |
| Reproducibility | Good when URL+SHA256 pinned (already in workflow). VERIFIED. | Good if pinned. | Harder (toolchain/checkout size/caches). |
| Local dev feasibility on this machine | No local MSVC; CI needed. VERIFIED constraint. | Same. | Worse (also needs Chromium checkout/build). |
| Security controls in build | SHA256 pin, sandbox forced ON. VERIFIED. | Must replicate. | Must build sandbox/bootstrap correctly. |
| Interface/test integration | Existing Phase73HostTests and companion build patterns reusable. | Reuse with version bump. | New build graph and tests needed. |
| Maintenance cost | Low-medium. | Low-medium after migration. | Very high. |

## Recommendation (build/CI only)

CEF 156 is currently the only baseline with proven CI packaging in this repo. Newer CEF is the next upgrade candidate once stable and pinned. Direct Chromium Content API is not CI-feasible with current project infrastructure.
