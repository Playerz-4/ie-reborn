# Vega Third-Party SBOM-Style Inventory (Phase 7.3D.1A)

**Date:** 2026-12-23  
**Basis:** `arkmage2/Jade` @ `2de4f2ef6fc30bfd516f862fa65f651ee1e72487` — `patches/MANIFEST.md`, `patches/patches.tsv`, `patches/BUILD_NOTES.md`, `patches/gn/*/args.gn`, `README.md`; ChromiumDash; official Chromium `LICENSE`.

**Important:** No Vega checkout, binary, or generated `about:credits` was produced. All third-party versions below are pinned **base commits** from Jade's manifest, not fully resolved dependency trees. Licenses not independently verified in this phase are marked **UNVERIFIED**; no versions or licenses have been invented.

## 1. Core components

| Dependency | Version / commit | License | Source | Status |
|---|---|---|---|---|
| Chromium (main checkout) | `160.0.8166.0`, branch `8166`, commit `2618d6374589d9c37d46949b0d3d19eca029e81a` | BSD-style 3-clause ("Copyright 2015 The Chromium Authors") | `https://github.com/chromium/chromium.git` (unmanaged gclient) | VERIFIED base & root license; patched by `0001-chromium.patch` (1013 paths); binary NOT built |
| Content Shell (`content/shell`) | same checkout | Chromium BSD-style 3-clause (part of Chromium tree) | Chromium checkout | VERIFIED embedder target (`content_shell` -> `vega.exe`); NOT built |
| Jade Chromium patches | 26 patches (`0001`–`0157`) | **GPL-3.0** (`arkmage2/Jade/LICENSE`) | `https://github.com/arkmage2/Jade`, `patches/` | VERIFIED manifest; full patch audit UNRESOLVED; no patch code copied |
| Jade host / bridge / installer | HEAD `2de4f2ef6fc30bfd516f862fa65f651ee1e72487` | **GPL-3.0** | `https://github.com/arkmage2/Jade` | VERIFIED source-level; NOT built/copied; HKLM + Root CA behavior rejected |

## 2. Patched dependency repositories (26 manifest rows, exact base commits)

| # | Dependency | Pinned base commit | Patch | Paths | License | Status |
|---|---|---|---|---:|---|---|
| 1 | Chromium root (`.`) | `2618d6374589d9c37d46949b0d3d19eca029e81a` | `0001-chromium.patch` | 1013 | BSD-style 3-clause + patched by GPL-3.0 Jade patch | Base VERIFIED; full license interactions UNRESOLVED |
| 2 | `net/third_party/quiche/src` | `ac027f3065b8dcdf268386040785a5dc759f79a9` | `0008-net-third_party-quiche-src.patch` | 1 | UNVERIFIED | Base/patch VERIFIED |
| 3 | `third_party/angle` | `d1c0f87e4626e19a4803cda526afa7eeffbe109a` | `0010-third_party-angle.patch` | 252 | UNVERIFIED (ANGLE is BSD-style in upstream, **not verified for this checkout**) | Base/patch VERIFIED; plus locally provisioned `D3DCompiler_43.dll` |
| 4 | `third_party/boringssl/src` | `8f2554dc344d403fd6d628773d39637c323eb801` | `0014-third_party-boringssl-src.patch` | 3 | UNVERIFIED (upstream includes OpenSSL/ISC-style notices; **not verified here**) | Base/patch VERIFIED |
| 5 | `third_party/content_analysis_sdk/src` | `0a0e7ea516249e786d5a8884552bbd6e163d89cb` | `0023-third_party-content_analysis_sdk-src.patch` | 2 | UNVERIFIED | Base/patch VERIFIED |
| 6 | `third_party/cpuinfo/src` | `3ce3d87adef69f04e196e25b7f754028d12750c4` | `0025-third_party-cpuinfo-src.patch` | 4 | UNVERIFIED | Base/patch VERIFIED |
| 7 | `third_party/dav1d/libdav1d` | `4e3ab21fbbf84a4bd283ea27f96287fcd7c228c1` | `0031-third_party-dav1d-libdav1d.patch` | 3 | UNVERIFIED | Base/patch VERIFIED |
| 8 | `third_party/dawn` | `922930e3193753e58591f14a96ab116e5d630964` | `0032-third_party-dawn.patch` | 8 | UNVERIFIED | Base/patch VERIFIED |
| 9 | `third_party/ffmpeg` | `53a707254426e7e01f2873eb8175def1b9e681ab` | `0052-third_party-ffmpeg.patch` | 2 | **UNVERIFIED / HIGH RISK** (FFmpeg can be LGPL 2.1+ or GPL 2+ depending on build flags; `ffmpeg_branding = "Chrome"`, `proprietary_codecs = true` in GN args) | Base/patch VERIFIED; licensing REQUIRES REVIEW |
| 10 | `third_party/googletest/src` | `e882c36410197464e3429546e6a7d5e217bde51e` | `0062-third_party-googletest-src.patch` | 1 | UNVERIFIED (BSD-3-Clause upstream; **not verified here**) | Base/patch VERIFIED |
| 11 | `third_party/icu` | `d3c612f4414600bd06a68db89944df130b5bc248` | `0067-third_party-icu.patch` | 6 | UNVERIFIED (ICU License / MIT-like upstream; **not verified here**) | Base/patch VERIFIED |
| 12 | `third_party/ink/src` | `bbbdbe3be2cf7717e88c6384689bfd698c3a9b46` | `0068-third_party-ink-src.patch` | 1 | UNVERIFIED | Base/patch VERIFIED |
| 13 | `third_party/libaom/source/libaom` | `b98ccec5779f836f37e75a1baae1114dad44626e` | `0076-third_party-libaom-source-libaom.patch` | 2 | UNVERIFIED | Base/patch VERIFIED |
| 14 | `third_party/libc++/src` | `64f64c14ae2f4653af875bd172462a4c5e6afe18` | `0077-third_party-libc++-src.patch` | 3 | UNVERIFIED (Apache-2.0 with LLVM exception upstream; **not verified here**) | Base/patch VERIFIED |
| 15 | `third_party/libvpx/source/libvpx` | `d3335af9e8ec27395f66206be08e786e3de05e60` | `0087-third_party-libvpx-source-libvpx.patch` | 1 | UNVERIFIED | Base/patch VERIFIED |
| 16 | `third_party/libwebp/src` | `68dd1c3040d500f56fe7ffb754b1813fb64b5887` | `0089-third_party-libwebp-src.patch` | 2 | UNVERIFIED | Base/patch VERIFIED |
| 17 | `third_party/pdfium` | `d87a8615e382cf84245e4634b4c43a44c3ae5cae` | `0112-third_party-pdfium.patch` | 1 | UNVERIFIED | Base/patch VERIFIED; PDF enabled in GN args |
| 18 | `third_party/perfetto` | `6fffac7ff1049fe42dd61c5b25141c237af22b38` | `0113-third_party-perfetto.patch` | 1 | UNVERIFIED (Apache-2.0 upstream; **not verified here**) | Base/patch VERIFIED |
| 19 | `third_party/skia` | `e653351f4bbac3e46e93c00c5b0bffbc5270ce37` | `0126-third_party-skia.patch` | 26 | UNVERIFIED | Base/patch VERIFIED |
| 20 | `third_party/sqlite/src` | `c1172ac3c91edb02a86ea9ce479ef5b5fe5c6f34` | `0137-third_party-sqlite-src.patch` | 1 | UNVERIFIED (public domain upstream; **not verified here**) | Base/patch VERIFIED |
| 21 | `third_party/swiftshader` | `708e9e77773860bbb2ad9bb2d61b451de4b84e31` | `0138-third_party-swiftshader.patch` | 322 | UNVERIFIED | Base/patch VERIFIED; software GL fallback enabled |
| 22 | `third_party/vulkan-loader/src` | `0b137080f608a1f99527f1b123424545f2d9ba49` | `0144-third_party-vulkan-loader-src.patch` | 3 | UNVERIFIED (Apache-2.0 upstream; **not verified here**) | Base/patch VERIFIED |
| 23 | `third_party/vulkan_memory_allocator` | `82a9d47e4f9d91f0e32d2b6acd9714fcee1933a0` | `0148-third_party-vulkan_memory_allocator.patch` | 1 | UNVERIFIED (MIT-like upstream; **not verified here**) | Base/patch VERIFIED |
| 24 | `third_party/webrtc` | `075063e021711eeef8a8ae43a0e9664f0b9ab7dc` | `0153-third_party-webrtc.patch` | 13 | UNVERIFIED (BSD-style + third-party mix upstream; **not verified here**) | Base/patch VERIFIED |
| 25 | `third_party/xnnpack/src` | `82be86388c131862c3673c177d9dbcd5d3e3844d` | `0155-third_party-xnnpack-src.patch` | 1 | UNVERIFIED (BSD-3-Clause upstream; **not verified here**) | Base/patch VERIFIED |
| 26 | `v8` | `d46f738f11ed162ceb8f8acf6a3373ce618e377e` | `0157-v8.patch` | 5 | UNVERIFIED (BSD-style upstream; **not verified here**) | Base/patch VERIFIED |

## 3. GN-enabled features and excluded / external inputs

| Component | Version / source | License | Status |
|---|---|---|---|
| Widevine CDM / library CDMs | `enable_widevine = true`, `enable_library_cdms = true`; optional manifest-validated CDM discovery | Proprietary Google Widevine terms — **UNVERIFIED** | UNRESOLVED; must not redistribute unlicensed CDM |
| Proprietary codecs | `proprietary_codecs = true`, `ffmpeg_branding = "Chrome"` | Patent/codec licensing — **UNVERIFIED** | UNRESOLVED; requires licensing review |
| Locales, fonts, bundled Chromium assets | Chromium checkout resources (partial localizations: EN/DE/PL/RU fully localized) | Mixed Chromium/third-party font notices — **UNVERIFIED** | UNRESOLVED |
| `sandbox/win/wow_helper/wow_helper.exe` | Built from included patch sources / locally provisioned (AMD64 WOW64 helper for x86) | Chromium-derived + local provision — **UNVERIFIED** | EXCLUDED from Jade source export; required for x86 build |
| `third_party/angle/modernie_d3d/{x86,x64}/D3DCompiler_43.dll` | Locally provisioned Microsoft DLL | Microsoft redistributable terms — **UNVERIFIED** | EXCLUDED from export; required for ANGLE build |
| `content/shell/browser/progwrp_64.zip`, ETW `*.BIN` | Generated or excluded Chromium files | **UNVERIFIED** | EXCLUDED from export |
| External runtime shims / signing material | Local staging tree / `installer/certs` (outside Git) | **UNVERIFIED** | EXCLUDED; source export cannot produce signed release |

## 4. Context only — NOT part of Vega SBOM
`Development/cef` currently holds **CEF `156.0.35+gee5e2fa+chromium-156.0.8078.149`** (x86 + x64), `LICENSE.txt` = BSD-3-Clause (Marshall A. Greenblatt / Google), with `CREDITS.html` third-party notices. This is the **C2 companion renderer**, already staged and used only for compile/package validation; it is **not** Vega and is listed here solely to prevent conflation.

## 5. SBOM gaps requiring a future build/checkout
1. Generate full transitive dependency tree via `gclient sync` + `gn` / `about:credits` for Chromium `2618d637...` with Vega GN args.
2. Verify each dependency's license text at its pinned revision, including FFmpeg configuration and proprietary codec flags.
3. Verify licenses and provenance of excluded/local binary inputs and Widevine CDM.
4. Confirm GPL-3.0 boundary of Jade patches over the BSD-licensed Chromium tree with qualified licensing review.
