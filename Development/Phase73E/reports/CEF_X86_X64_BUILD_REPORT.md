# CEF x86/x64 Build Report (Phase 7.3E.1)

**Date:** 2026-12-23

## Local build

- x86: NOT RUN (no local MSVC toolchain).
- x64: NOT RUN (no local MSVC toolchain).

## CI build

Workflow: `.github/workflows/build-phase73e-cef.yml` (`Build Phase 7.3E.1 CEF Dependency Integration`)  
Run: `51329674380` (success)  
URL: https://github.com/Playerz-4/ie-reborn/actions/runs/51329674380  
Branch: `phase73e1-cef-dependency`  
Commit: `481186e` (trigger) / `259785a` (Phase 7.3E.1 integration base)

Matrix:
- x86 (`windows32`, Win32, expected SHA256 `0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C`) — **PASS**
- x64 (`windows64`, x64, expected SHA256 `F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE`) — **PASS**

Evidence (from job logs):
- x86 hash: `CEF_SHA256=0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C` (matches expected)
- x64 hash: `CEF_SHA256=F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE` (matches expected)
- Version macros (both): `CEF_VERSION_MAJOR=156`, `CEF_VERSION_MINOR=0`, `CEF_VERSION_PATCH=35`, `CHROME_VERSION_BUILD=8078`, `CHROME_VERSION_PATCH=149`
- CMake: `Phase73E: approved CEF version verified (156.0.35+chromium-8078.149)` (both)
- Build/link: `Phase73ECefCheck.vcxproj -> ...\Release\Phase73ECefCheck.exe` (both)
- PE architecture: x86 job `14C machine (x86)`; x64 job `8664 machine (x64)`
- Runtime dependency checks: `libcef.dll`, `icudtl.dat`, `v8_context_snapshot.bin` presence validated by workflow step (PASS)
- Artifacts uploaded: `Phase73E1-x86-logs/outputs`, `Phase73E1-x64-logs/outputs`

## Acceptance

x86 build: PASS
x64 build: PASS
