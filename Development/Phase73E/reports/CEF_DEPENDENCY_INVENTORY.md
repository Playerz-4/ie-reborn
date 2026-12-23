# CEF Dependency Inventory (Phase 7.3E.1)

**Date:** 2026-12-23  
**Scope:** Inspection only; no renderer launched, no registry changes.

## Approved baseline (D.2, not reopened)
- CEF: `156.0.35+gee5e2fa+chromium-156.0.8078.149`
- CEF branch: 8078 Extended
- Chromium: `156.0.8078.149`
- CEF commit: `ee5e2fa6b9f1e76853dbb0e88f866bbbca58ee78`
- Chromium commit: `9f3bdf990179fe1c34dbeb23fef51d8b854c6410`

## Local package locations (workspace)

| Item | Path | Present |
|---|---|---|
| CEF x86 full archive (pinned) | `Development/cef/cef32-full.tar.xz` | YES |
| CEF x64 full archive (pinned) | `Development/cef/cef64-full.tar.xz` | YES |
| CEF x86 small archive (non-pinned name) | `Development/cef/cef32.tar.xz` | YES (hash does NOT match C2 pin; not used) |
| CEF x64 small archive (non-pinned name) | `Development/cef/cef64.tar.xz` | YES (hash does NOT match C2 pin; not used) |
| Extracted x86 full distribution | `Development/cef/full86/cef_binary_156.0.35+gee5e2fa+chromium-156.0.8078.149_windows32/` | YES |
| Extracted x64 full distribution | `Development/cef/full64/cef_binary_156.0.35+gee5e2fa+chromium-156.0.8078.149_windows64/` | YES |
| Extracted x86 runtime/minimal dir | `Development/cef/x86/` (`Release`, `cef_version.json`, `CREDITS.html`, `LICENSE.txt`, `README.txt`) | YES |
| Extracted x64 runtime/minimal dir | `Development/cef/x64/` (same shape) | YES |

## Required build components (verified present in full distributions)

Both x86 and x64 full distributions contain: `cmake/` (`FindCEF.cmake`), `include/` (`cef_version.h`, `cef_app.h`, `cef_sandbox_win.h`...), `libcef_dll/`, `Release/` (`libcef.lib`), `Resources/`, `CMakeLists.txt`.

## C2 reference (inspected, not modified)

- Workflow: `.github/workflows/build-companion.yml`
- CEF download URL pattern: `https://cef-builds.spotifycdn.com/cef_binary_156.0.35%2Bgee5e2fa%2Bchromium-156.0.8078.149_<platform>.tar.xz`
- Pinned SHA256 (x86): `0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C`
- Pinned SHA256 (x64): `F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE`
- CMake pattern: `CEF_ROOT` + `find_package(CEF)` + `libcef_dll_wrapper` + `USE_SANDBOX ON` + bootstrap copy.

## Phase 7.3E integration layout

Created `Development/Phase73E/` with CMake, compile-only check target, version pins, and reports. CEF binary packages are not copied into git; CI downloads pinned archives and verifies SHA256; local builds can point `CEF_ROOT` to verified local full distribution.
