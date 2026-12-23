# Vega Chromium Provenance Report (Phase 7.3D.1A)

**Date:** 2026-12-23  
**Status:** CHROMIUM BASE & PATCH SET VERIFIED (source-level); BUILD REPRODUCIBILITY & FULL PATCH AUDIT UNRESOLVED

Evidence base: read-only inspection of local `arkmage2/Jade` research clone at commit `2de4f2ef6fc30bfd516f862fa65f651ee1e72487` (`patches/BUILD_NOTES.md`, `patches/MANIFEST.md`, `patches/patches.tsv`, `patches/gn/*/args.gn`, `README.md`, header of `patches/0001-chromium.patch`) plus independent verification via ChromiumDash and official Chromium `LICENSE`.

## 1. Chromium base (VERIFIED)

| Item | Verified value | Source of verification |
|---|---|---|
| Chromium base version | **`160.0.8166.0`** (Canary branch `8166`) | `patches/BUILD_NOTES.md`: "Chromium branch 8166 at commit ... (160.0.8166.0)" |
| Exact Chromium source revision | **`2618d6374589d9c37d46949b0d3d19eca029e81a`** | `BUILD_NOTES.md`, `MANIFEST.md`, `patches.tsv`, and independently via ChromiumDash `fetch_commit` |
| ChromiumDash confirmation | `Create chrome_branch_deps.json for branch 8166`, Canary `160.0.8166.0`, `Cr-Branched-From: main@{#1745488}`, tree `https://chromium.googlesource.com/chromium/src.git/+/2618d6374589d9c37d46949b0d3d19eca029e81a` | `chromiumdash.appspot.com/fetch_commit` |
| Declared browser UA / Client Hints version | `160.0.8195.44` | Jade `README.md`; `BUILD_NOTES.md` explicitly warns "The declared browser version in Jade can differ from the actual source revision" |
| Embedder base | **Chromium `content/shell` (`content_shell.exe`)** — NOT stock CEF | `BUILD_NOTES.md`: `siso.bat ninja -offline -C $out content_shell`; `README.md`: "Chromium emits content_shell.exe. The release staging script validates it and stages it as vega.exe" |
| GN build targets / configs | `ModernShell_x86`, `ModernShell_x64`, `ModernShell_legacy_x64` (exact `args.gn` snapshots in `patches/gn/`) | `BUILD_NOTES.md`, `patches/gn/*/args.gn` |

## 2. Chromium & dependency patch set (VERIFIED at manifest level)

`patches/MANIFEST.md` and `patches/patches.tsv` pin **26 independent repositories** (main Chromium checkout + 25 dependency repos) with exact base commits and patch filenames. `0001-chromium.patch` spans **1,013 paths** (3,478,312 bytes); `0138-third_party-swiftshader.patch` spans **322 paths** (5,992,432 bytes); `0010-third_party-angle.patch` spans **252 paths**. Full patch contents were **not** audited line-by-line (3.4 MB + 6.0 MB + 2.9 MB of diff); only targeted inspection was performed.

Custom modifications verified by targeted inspection:
- `content/shell/browser/ModernIEPipeClient.cpp/.h` — named-pipe client for host IPC.
- `content/shell/browser/modern_ie_adblock.*`, `modern_ie_loopback.*`, `modern_ie_flash.*` — built-in adblock, localhost download handoff, Flash handling.
- `jade_legacy_x64` GN flag selecting legacy Windows subsystem baseline (`args.gn` in `ModernShell_legacy_x64`).
- Switch stripping in `ContentBrowserClient`: removes `no-sandbox`, `disable-gpu-sandbox`, `single-process`, `disable-web-security`, `ignore-certificate-errors`, `remote-debugging-port`, `run-layout-test`, etc. (**hardening in favor of sandbox; verified as removal of switches**).
- `BUILD_NOTES.md` states patched compiler/linker configuration supplies the NT5/legacy baseline and runtime compatibility; hosted GPU probe prefers D3D11/hardware OpenGL with SwiftShader fallback (`--use-gl=angle --use-angle=swiftshader --enable-unsafe-swiftshader`).
- GN args enable `enable_pdf = true`, `enable_printing = true`, `proprietary_codecs = true`, `ffmpeg_branding = "Chrome"`, `enable_library_cdms = true`, `enable_widevine = true`, `angle_enable_d3d9 = true`, `angle_enable_gl = true`, `symbol_level = 1`, `is_component_build = false`.

**No CRX/Chrome extension subsystem** was identified in the patch or `args.gn` (consistent with `Documentation/PHASE6-ARCHITECTURE-DECISION.md` §4.1); extension-like behavior is built-in adblock and HKCU registry Userscripts. This is a **targeted-search finding, not an exhaustive proof of absence**.

## 3. Build system & required toolchain (VERIFIED from `BUILD_NOTES.md` / `README.md`)

- **Engine:** Windows build machine with `depot_tools`; `gclient config --unmanaged https://github.com/chromium/chromium.git`; `gclient sync --revision "src@2618d637..." --nohooks`; apply each patch in `patches.tsv` at its listed checkout root with exact base-commit assertion; `gclient runhooks`; `gn gen out/<target>`; `siso.bat ninja -offline -C out/<target> content_shell` (or `ninja -C out/<target> content_shell`).
- **Host:** Visual Studio with ATL and **v141_xp** toolset; `msbuild host/ModernIEFrame.vcxproj /p:Configuration=Modern|Legacy-x64 /p:Platform=Win32|x64 /p:PlatformToolset=v141_xp` (`/Zc:threadSafeInit-`).
- **Installer packaging:** WiX 3.14, Windows SDK SignTool, Python 3.12 x64 with `pefile` and `msilib`; maintainer-provisioned signing material under `installer/certs`. Source export **cannot** produce a signed release on its own.
- **Chromium toolchain/SDK version pinned by checkout:** **UNRESOLVED** from local evidence (requires the actual pinned checkout's `DEPS`/toolchain files, not downloaded). Official Chromium Windows build docs for current main require Windows 10+, VS 2026 (>= 18.0); that is **not** proof of the exact toolchain for branch `8166`.
- **Excluded / locally provisioned binary inputs** (`MANIFEST.md`): `sandbox/win/wow_helper/wow_helper.exe` (AMD64 WOW64 sandbox helper for x86 build; PE excluded from export), `third_party/angle/modernie_d3d/{x86,x64}/D3DCompiler_43.dll`, `content/shell/browser/progwrp_64.zip`, `chrome/app/etw_events/MSG00001.bin`, `chrome/app/etw_events/chrome_events_winTEMP.BIN`. External runtime shims and licensed CDMs belong in a local staging tree outside Git.

## 4. Supported architectures & Windows versions

| Aspect | Verified statement |
|---|---|
| Engine architectures | x86, x64, and `legacy-x64` (`jade_legacy_x64 = true`) |
| Host architectures | Win32 and x64 (plus `Legacy-x64` configuration) |
| Jade-supported OS/IE | XP SP3 through Windows 8.1 / IE7–IE11 (Desktop IE only) per `README.md` |
| Windows 10 / 11 | **Explicitly blocked by Jade installer** (`installer/src/Jade.wxs`, native `unsupportedWindows()` gate in `installer/src/JadeInstallerCA.cpp`); upstream states Win10/11 not supported |
| Chromium 160 official baseline | Official Chromium Windows build docs require Windows 10 or newer; Jade's patched compiler config attempts legacy Windows backport. Exact runtime OS support for the Vega binary **UNRESOLVED / NOT VERIFIED BY EXECUTION** |
| Windows 11 target of IE Reborn | **Incompatible with Jade/Vega upstream support matrix** — a major practical blocker independent of licensing |

## 5. Verified facts vs assumptions vs unresolved

**Verified facts:** exact repo/commit, Chromium branch/commit (independently corroborated), content_shell embedder, 26-patch manifest with base commits, GN args, build commands, switch-stripping hardening, Win10/11 block, excluded binary inputs.

**Assumptions NOT verified:** that Jade's legacy patches actually produce a working, secure content_shell on the pinned checkout without the excluded binaries; that Jade's security hardening equals current Chromium security guarantees (upstream explicitly denies this: "hardening goal, not a verified security equivalence claim"); that no extension subsystem exists (targeted grep only).

**UNRESOLVED:** exact pinned Chromium toolchain/SDK version; full audit of 1,013 + 322 + 252 patched paths and 25 dependency patches; provenance/license of excluded binaries, external runtime shims, and CDMs; build reproducibility on this device or GitHub Actions; any runtime behavior (no build/launch performed).
