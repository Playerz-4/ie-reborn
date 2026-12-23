# Vega Integration Report (Phase 7.3 Audit)

**Status:** Audit updated. Vega remains required renderer by owner decision, but **not built/integrated/tested**.

## Known facts (Jade evidence)
- Vega is patched Chromium Content Shell (Chromium 160.0.8166.0 / 2618d637..., per Jade `patches/BUILD_NOTES.md`/`MANIFEST.md`).
- Build requires depot_tools, exact Chromium revision sync, many patches, GN args; produces content_shell/vega.
- Jade launch uses named pipe + parent HWND + user-data-dir + process model flags; watchdog/bridge manages cleanup.
- Excluded/proprietary/runtime items in Jade packaging notes (e.g. wow_helper, D3DCompiler_43.dll, CDMs/shims) require separate handling.

## Constraints
- Keep Chromium sandbox enabled.
- No admin/machine-wide install.
- No Protected Mode bypass.
- No GPL-3.0 Jade code copy without explicit licensing decision.
- No unverified binary download.

## Feasibility / blockers
| Area | Status |
|---|---|
| Renderer requirement (Vega) | Owner-approved target |
| Build path | BLOCKED (no approved build env/provenance in this session) |
| Per-user runtime | Plausible (AppData install/profile) if binaries available |
| Sandbox | Must remain ON |
| CRX/MV3 extension support | **UNVERIFIED / not proven** in Vega |
| Licensing/provenance | BLOCKED pending audit (Chromium third-party + Jade GPL-3.0) |

## Next step
Produce source/build provenance plan and minimal Vega host protocol spec (ReB0rn Bridge) without downloading binaries or registering system components.
