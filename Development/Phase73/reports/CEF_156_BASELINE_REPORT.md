# CEF 156 Baseline Report (Phase 7.3D.2)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — no download/build/install/launch performed

## 1. Exact version / source / commits (VERIFIED)

| Field | Value | Evidence |
|---|---|---|
| CEF version | `156.0.35+gee5e2fa+chromium-156.0.8078.149` | `Development/cef/x64/cef_version.json`, `Development/cef/x64/README.txt` |
| CEF platform (local packages) | `windows64` (x64) present; x86 package also present in `Development/cef/x86` / workflow expects `windows32` | local `cef_version.json` (x64), `Development/cef/cef32*.tar.xz`/`cef64*.tar.xz`, `build-companion.yml` matrix |
| CEF commit | `ee5e2fa6b9f1e76853dbb0e88f866bbbca58ee78` (branch 8078) | CEF README.txt; Bitbucket/GitHub PR #4401 "Update to Chromium version 156.0.8078.149" |
| CEF source repo | `https://github.com/chromiumembedded/cef.git` (also Bitbucket mirror) | README.txt; CEF docs |
| Chromium version | `156.0.8078.149` | README.txt, cef_version.json |
| Chromium commit | `9f3bdf990179fe1c34dbeb23fef51d8b854c6410` | README.txt |
| CEF branch / channel | 8078 / Chromium 156, **Extended** (branch date Oct 2026, last refresh Jan 4 2027 per branches page) | CEF `branches_and_building` page |
| Local binary distribution date | December 14, 2026 | README.txt |

## 2. Licensing / redistribution (VERIFIED base, UNRESOLVED full audit)

- CEF LICENSE.txt: BSD-3-Clause style (Copyright Marshall A. Greenblatt, portions Google). VERIFIED locally.
- Chromium LICENSE is BSD-style; full third-party credits in `CREDITS.html` (present locally in `Development/cef/x64/CREDITS.html`). VERIFIED.
- Redistribution: CEF binary distributions are redistributable under BSD terms with required notices; exact obligations depend on included third-party components/codecs. README.txt includes "REDISTRIBUTION" section (local). PARTIALLY VERIFIED.
- CEF sandbox/bootstrap (M138+): `cef_sandbox` static lib not usable with arbitrary external toolchains; bootstrap executables (`bootstrap.exe`/`bootstrapc.exe`) or building inside CEF/Chromium tree required. VERIFIED by `sandbox_setup.md`.

## 3. Windows 11 / runtime / sandbox

| Item | Assessment | Evidence |
|---|---|---|
| Windows deployment target | Win 10+ | CEF branches page (8078: Win 10+ deployment) |
| Windows 11 runtime | FEASIBLE/EXPECTED (Win10+ target) | CEF docs; no Win11-specific block observed |
| Sandbox support | YES. `no_sandbox` defaults off; sandbox requires same exe + bootstrap + `cef_sandbox_info_create()` passed to `CefExecuteProcess`/`CefInitialize`. | `sandbox_setup.md`, `cef_sandbox_win.h` docs |
| Sandbox in C2 | ENABLED (`USE_SANDBOX ON`, `CEF_USE_BOOTSTRAP`, copies `bootstrap.exe` as `IERebornCompanion.exe`) | `Development/companion/CMakeLists.txt`, `build-companion.yml` (`-DUSE_SANDBOX=ON`) |
| `--no-sandbox` | Forbidden by project; CEF supports disabling but we must not. | policy + CEF settings |

## 4. Per-user deployment feasibility

- CEF runtime is file-copy deployable (DLLs/resources/locales/pak/icudtl/v8 snapshot). README.txt lists required components. VERIFIED.
- C2 already packages per-user-style artifact (Release dir + bootstrap renamed). No HKLM/admin/service. VERIFIED by workflow/CMake.
- `cache_path`/`root_cache_path` can be set to `%LOCALAPPDATA%\IE-Reborn\Profiles\...` (CEF setting; ESTIMATE based on CEF API norms, not re-verified in this phase).
- x86/x64: both archives exist locally and CI matrix builds both. VERIFIED.

## 5. Process / embedding / interface fit

- CEF provides multi-process browser (browser/render/GPU/network/utility) with sandboxed subprocesses. VERIFIED.
- Embedding: `CefBrowserHost::CreateBrowser` / views/windowed modes; can host child HWND (suitable for `HostWindowContract` parent). ESTIMATE for DocObject child-hosting specifics.
- Fits existing `VegaHost`/`VegaProcess` external-process model: CEF can run as separate browser process; bridge can use named pipes. Also fits current C2 companion (separate process) pattern. VERIFIED as architectural fit.
- Existing C2 integration is already CEF 156 (compile PASS x86/x64, CI 51281424269). VERIFIED.

## 6. Build / CI

- Build requires CEF binary distribution (or source build). C2 workflow downloads official Spotify CDN standard binary distribution, verifies SHA256, configures CMake with `CEF_ROOT`, builds with MSVC on `windows-latest`. VERIFIED.
- Pinned SHA256s in workflow: x86 `0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C`, x64 `F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE`. VERIFIED.
- No local MSVC; CI viable. VERIFIED.

## 7. Risks / disadvantages

- M138+ sandbox model means external MSVC-linked apps must use bootstrap exe or build inside Chromium toolchain; this constrains integration shape (already handled by C2). VERIFIED.
- CEF 156 is Extended but will age out (last refresh Jan 4 2027 per CEF page). UNVERIFIED beyond that date.
- Full extension runtime not provided by CEF Alloy/standard embedding (see extension report).
- Codec/Widevine/proprietary media licensing needs separate audit for redistribution.
