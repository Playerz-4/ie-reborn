# Vega Repository Identification Report (Phase 7.3D.1A)

**Date:** 2026-12-23  
**Status:** IDENTIFIED — "Vega" is not a standalone repository; it is the patched Chromium Content Shell build product of `arkmage2/Jade`

> Supersedes the initial search-only draft of this report, which marked identity UNRESOLVED before the local read-only Jade research clone documentation was consulted.

## 1. Exact project identification (VERIFIED)

| Item | Verified value | Evidence |
|---|---|---|
| Exact repository URL | `https://github.com/arkmage2/Jade` | `gh api repos/arkmage2/Jade`; local clone `origin` |
| Repository owner | `arkmage2` | GitHub API `full_name`: `arkmage2/Jade` |
| Project name | **Jade** (Vega is its engine build product) | `README.md`, `patches/BUILD_NOTES.md` |
| Repository description | "Native Internet Explorer modern Chromium-based rendering engine layer" | GitHub API |
| License | **GPL-3.0** | GitHub API `license.spdx_id`; local `LICENSE` (GPLv3, 35,823 B); `installer/License.rtf` |
| Created / last push | 2026-12-20T05:09:44Z / 2026-12-20T20:43:03Z | GitHub API |
| Archived / disabled / fork | `false` / `false` / `false` | GitHub API |
| Activity | 42 stars, 2 open issues; recent creation (Dec 2026), no archived notice; activity level beyond Dec 20 2026 **UNVERIFIED** | GitHub API |
| Exact HEAD commit inspected | `2de4f2ef6fc30bfd516f862fa65f651ee1e72487` ("Delete id_ed25519.pub.pub", 2026-12-20 20:43:03 +0100) | Local read-only clone `C:\Users\stum2017014310\AppData\Local\Temp\opencode\jade-research`; GitHub commit API confirms SHA |
| Latest relevant release / tag | Tag `Public_testing` = **Release 1.0.10**, published 2026-12-20T05:20:51Z; assets `Jade-Setup-x86.msi`, `Jade-Setup-x64.msi`, plus `-SHA256.msi` companions | GitHub releases/tags API |
| Source archive availability | GitHub serves source ZIP/tar.gz for commits/tags; **NOT downloaded** in this phase (restriction: no Vega/Jade source archive download) | Repository is public on GitHub; no archive retrieved |
| Independently maintained vs derived from Jade | **Derived from Jade** — Vega is Jade's patched `content_shell.exe` staged as `vega.exe`; no separate Vega upstream repository exists in the verified sources | `README.md` "Building from Source", `patches/BUILD_NOTES.md`, `patches/MANIFEST.md` |

**Exact Vega definition (verified):** `Vega` = Chromium branch `8166` (`160.0.8166.0`, commit `2618d6374589d9c37d46949b0d3d19eca029e81a`) with Jade's 26-patch set applied, built as GN target `content_shell` (`content_shell.exe`), then staged as `vega.exe`. It is **not** stock CEF and **not** a separate browser repository.

## 2. Why the earlier web search failed

Generic searches for "Vega" returned unrelated projects. The decisive evidence was already present locally in `Documentation/JADE-RESEARCH.md` and `Documentation/PHASE6-ARCHITECTURE-DECISION.md`, which name upstream `https://github.com/arkmage2/jade` and cite a local read-only research clone containing `patches/BUILD_NOTES.md` and `patches/MANIFEST.md`. No guess based on a repository name was used.

## 3. Alternatively named candidates (documented separately — NOT the proposed renderer)

| Candidate | Owner / URL | What it actually is | Verdict |
|---|---|---|---|
| `vega/vega` | `github.com/vega/vega` | Vega visualization grammar (JS/Canvas/SVG); explicitly does not support IE directly | **NOT Vega renderer** |
| `vega/vega-webgpu` | `github.com/vega/vega-webgpu` | WebGPU renderer for data visualizations | **NOT Vega renderer** |
| `vega.works` | `support.vega.works` | Web platform/SaaS service; docs state IE unsupported | **NOT Vega renderer** |
| AMD Radeon "Vega" | hardware codename | GPU architecture referenced in Chromium bug reports | **Unrelated hardware name** |
| `JadeBrowser/Jade-Browser` | `github.com/JadeBrowser/Jade-Browser` | Small Chrome app demo | **NOT `arkmage2/Jade`** |
| `jadebrowser.com` | Jade Browser (Android/Chromium adblock browser) | Commercial Chromium browser; About page states additions are closed source | **Different "Jade" project; do not conflate** |
| `e3kskoy7wqk/Chromium-for-windows-7-REWORK` | `github.com/e3kskoy7wqk/...` | Windows 7 compatibility patches; tag `160.0.8166.0` (commit `b3dc1a6...`) | **Version number matches, but unrelated to Jade/Vega; must not be substituted** |

## 4. Unresolved questions
- Whether upstream `arkmage2/Jade` will remain active/maintained (repo created 2026-12-20; no long-term history available).
- Exact provenance and licensing of excluded/locally provisioned build inputs (`wow_helper.exe`, `D3DCompiler_43.dll`, external runtime shims, CDMs).
- Whether any separately maintained "Vega" fork exists outside the verified Jade source (no evidence found; not claimed impossible).

## 5. Compliance statement
This investigation was read-only: no Vega/Jade source archive or binary was downloaded, no Jade GPL-3.0 code was copied into `IE-Reborn`, no renderer was built or launched, and the Phase 7.3D launch guard is untouched.
