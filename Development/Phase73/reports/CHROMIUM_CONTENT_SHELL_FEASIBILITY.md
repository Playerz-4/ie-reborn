# Chromium Content Shell Feasibility (Phase 7.3D.1B)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — no Chromium source/binary downloaded, built, or launched

## 1. What Content Shell is (VERIFIED)

- `content/shell` is Chromium's minimal reference embedder of the Content API ("content shell is a test/example embedder"). It implements `content::ContentMainDelegate`, `ContentBrowserClient`, `ContentClient`, `BrowserMainParts`, and creates `WebContents` windows.
- Evidence: Chromium `content/shell/browser/shell_content_browser_client.cc` (BSD-3-Clause header, fetched from `chromium/src` main) shows a small browser client with basic navigation, DevTools, download naming, network context, and no `//chrome` extension UI.
- Chromium Content API contract (`content/public/README.md`): embedders implement `ContentBrowserClient`/`ContentMainDelegate` and call into Content; lower-layer code does not depend on `//chrome`.

## 2. Windows 11 support (VERIFIED for Chromium; UNVERIFIED for a specific IE-Reborn build)

| Item | Finding | Evidence level |
|---|---|---|
| Chromium Windows build OS requirement | "Windows 10 or newer" | VERIFIED — `docs/windows_build_instructions.md` (raw GitHub, current main) |
| Required toolchain (current main) | VS 2026 (>=18.0.0), "Desktop development with C++" + MFC/ATL, Windows 11 SDK 10.0.28000.2270, SDK Debugging Tools >= 10.0.26100.3323; `depot_tools`; GN+Siso/Ninja | VERIFIED (current main docs) |
| Disk/RAM | >=100 GB NTFS, >=8 GB RAM (16+ recommended) | VERIFIED (docs) |
| Windows 11 x64 runtime | Chromium targets Windows 10+; x64 supported (`target_cpu="x64"` default/normal) | VERIFIED (docs) / UNVERIFIED for branch 8166-specific pin |
| Branch-8166-specific toolchain | The Vega-relevant base is branch 8166 (`2618d637...`); exact VS/SDK required by that pinned checkout is UNRESOLVED without `DEPS`/checkout | UNRESOLVED |

## 3. Build / source availability (VERIFIED)

- Source: official Chromium Git (`fetch chromium` / `gclient sync`). Exact pinned revision can be selected (`--revision src@<commit>`).
- Build config: `gn gen out\Default` then `autoninja -C out\Default content_shell` (target exists per docs: "specify `chrome` as the target..." and `gn ls` can list targets; content_shell is a standard target in Chromium tree).
- No local MSVC toolchain is currently available on this machine (`vswhere`/`cl.exe`/`msbuild.exe` not found, per Phase 7.3C.3.1 report). GitHub Actions has Windows runners but building Chromium from source there is impractical (disk/time) — **build feasibility on available infrastructure: UNRESOLVED/LOW**.

## 4. Embedding capabilities (VERIFIED limits / ESTIMATE for IE Reborn use)

- Content Shell provides a standalone window hosting `WebContents`; it is not a reusable embedding SDK/library.
- For IE Reborn, "using Content Shell" would mean either (a) launching `content_shell` as a separate process and controlling it via a custom protocol/window parenting, or (b) copying/forking Content Shell into a ReB0rn-owned embedder. (a) is process-level integration, not in-process embedding; (b) becomes a clean-room/custom embedder project.
- Content Shell already supports command-line `--user-data-dir` pattern (Chromium-standard) and process-per-site/model isolation via Content API. **Specific command-line protocol for navigation/URL reporting would need ReB0rn-owned additions** (ESTIMATE).

## 5. Process isolation / sandbox (VERIFIED)

- Chromium Windows sandbox is user-mode, no special kernel driver, no admin required (`docs/design/sandbox.md` summary; Windows 10+). Renderer/GPU/utility processes are sandboxed by Content/Chromium architecture.
- `content_shell` uses normal Chromium multi-process architecture. Sandbox can be preserved if launched with normal Chromium sandbox bootstrap (no `--no-sandbox`).
- CEF 156 (already used by C2) demonstrates sandbox-preserving bootstrap via `bootstrap.exe` + `sandbox_info` on Windows — relevant precedent.

## 6. Per-user data/profile support (VERIFIED capability / ESTIMATE packaging)

- Chromium supports user-data directories via command line / `PathService` overrides; no HKLM required for data storage.
- A per-user packaged `content_shell`-derived binary can store profiles under `%LOCALAPPDATA%\IE-Reborn\Profiles\...` (ESTIMATE, standard Chromium behavior).
- Per-user installation is feasible **only if** ReB0rn controls packaging and does not use Chrome/Edge-style machine installers.

## 7. Redistribution and third-party obligations (UNRESOLVED, HIGH)

- Chromium source is BSD-style 3-clause (verified for root LICENSE at `2618d637...`), but a distributable build includes hundreds of third-party components requiring notice aggregation (`about:credits`).
- Codecs/Widevine: feature flags affect patent/licensing exposure (`proprietary_codecs`, `ffmpeg_branding`, Widevine CDM). A Windows 11-capable modern build would need a deliberate codec/CDM policy.
- No `about:credits` or full SBOM generated in this phase (no checkout/build performed).

## 8. Extension support (VERIFIED direction / UNRESOLVED completeness)

- Content Shell does **not** provide Chrome extension UI/runtime. Chromium `//extensions` exists as a layer intended to work with Content API hosts, but integration is non-trivial and actively being migrated (Igalia blog, 2026: "Extensions for Embedders" moving code to `//extensions`, demo via `app_shell` / `content_shell`-derived shell; Web Store/real-world support still in progress).
- **Conclusion:** do not assume Content Shell has Chrome-compatible CRX/MV2/MV3 extension support. Genuine extension runtime would be a major separate project.

## 9. Fit with IE Reborn constraints

| Constraint | Assessment |
|---|---|
| Per-user only / no HKLM / no admin | FEASIBLE if self-packaged (ESTIMATE) |
| No sandbox disable | FEASIBLE (Chromium default) |
| Windows 11 renderer runtime | FEASIBLE (Chromium Windows 10+ baseline) |
| Genuine IE ActiveX hosting | UNRESOLVED — separate from renderer; current BHO/DocObject activation blocked by ASR/policy |
| No GPL-3.0 Jade code | FEASIBLE (official Chromium is BSD-style) |
| Build reproducibility on available infra | LOW / UNRESOLVED (no local MSVC; Chromium build too large for normal CI) |

## 10. Summary
Official Chromium Content Shell is a **technically plausible renderer base** (Win11-capable, BSD-style, sandboxed, per-user data possible) but **not a ready-to-embed product** for IE Reborn. The real work would be a custom Content-API embedder/protocol/packaging project with major build/infra and legal-SBOM costs.
