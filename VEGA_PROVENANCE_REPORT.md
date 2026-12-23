# Vega Provenance and Licensing Audit (Phase 7.3D.1)

**Status: BLOCKED / UNRESOLVED (no Vega source or binary obtained; no Jade GPL-3.0 code copied)**

## Known facts (from prior project audit, `VEGA_INTEGRATION_REPORT.md`)
- Vega is described as a **patched Chromium Content Shell** based on Chromium **160.0.8166.0** (revision `2618d637...`), per Jade `patches/BUILD_NOTES.md` / `MANIFEST.md`.
- Build reportedly requires `depot_tools`, exact Chromium revision sync, multiple patches, GN args; produces `content_shell`/`vega` executable.
- Jade launch uses named pipe + parent HWND + user-data-dir + process model flags; watchdog/bridge handles cleanup.
- Excluded/proprietary/runtime items noted in Jade packaging notes (`wow_helper`, `D3DCompiler_43.dll`, CDMs/shims) require separate handling.

## Unresolved items (audit gaps)
| Item | Status |
|---|---|
| Exact Vega repository URL / commit / tag | UNRESOLVED (not verified in this session) |
| Exact Chromium base commit hash | UNVERIFIED (only partial `2618d637...` from prior audit notes) |
| List of Content Shell patches | UNVERIFIED |
| Third-party dependency inventory / SBOM | UNVERIFIED |
| Chromium BSD-style + third-party license redistribution obligations | UNVERIFIED / NOT PREPARED |
| Jade GPL-3.0 licensing implications for any copied adapter/patch code | UNRESOLVED — **no explicit licensing decision** |
| Build reproducibility (depot_tools, GN args, exact toolchain) | UNVERIFIED |
| Binary provenance/signature/verification | NO BINARY DOWNLOADED OR BUILT |

## Licensing implications (Jade GPL-3.0)
- Jade's GPL-3.0 code must **not** be copied, adapted, or distributed without an explicit licensing decision from the project owner/legal review.
- Chromium itself is BSD-licensed with many third-party component licenses; redistribution requires preserving license notices and complying with component-specific terms. Proprietary components (CDMs, etc.) are not included.
- This phase creates only **independent ReB0rn-authored** interfaces (`VegaConfig.h`, `VegaProcess.*`, `VegaLifecycle.h`, `VegaHost.*`, `BridgeProtocol.h`, `ipc_policy.py`, `HostWindowContract.h`). No Jade source was copied.

## Adapter decision
Because provenance and licensing are unresolved, `VegaProcess::launch()` deliberately refuses to start any renderer (`L"launch blocked: verified Vega binary/provenance not established (source-only phase)"`). The documented placeholder is a **verified-binary-gated adapter**, not a fake renderer implementation.

## Required before integration
1. Identify/license-clear an exact Vega source revision and patch set (or an owner-approved equivalent Chromium build).
2. Produce dependency/SBOM and license notices.
3. Reproducible build with recorded toolchain and artifact hashes.
4. Explicit decision on GPL-3.0 Jade code reuse (currently: none copied).
5. Signature/hash verification path before host will launch a binary.
