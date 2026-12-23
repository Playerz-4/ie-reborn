# CEF x86/x64 Build Report (Phase 7.3E.1)

**Date:** 2026-12-23

## Local build

- x86: NOT RUN (no local MSVC toolchain).
- x64: NOT RUN (no local MSVC toolchain).

## CI build

Workflow: `.github/workflows/build-phase73e-cef.yml` (`Build Phase 7.3E.1 CEF Dependency Integration`)

Planned matrix:
- x86 (`windows32`, Win32, SHA256 `0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C`)
- x64 (`windows64`, x64, SHA256 `F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE`)

Workflow checks:
- Downloads approved Spotify CDN CEF 156 standard distribution.
- Verifies SHA256.
- Verifies `cef_version.h` macros.
- Configures CMake with validated `CEF_ROOT`.
- Builds `Phase73ECefCheck` (Release).
- Validates PE machine type (`x86`/`x64`) and required runtime files.
- Uploads logs/artifacts.

CI dispatch attempt:
- `gh workflow run build-phase73e-cef.yml --repo Playerz-4/ie-reborn --ref phase73e1-cef-dependency` -> **404 workflow not found** (workflow exists on branch but not on default branch; not indexed for dispatch).

CI run: NOT EXECUTED.

## Acceptance

x86 build: FAIL (not executed)
x64 build: FAIL (not executed)
