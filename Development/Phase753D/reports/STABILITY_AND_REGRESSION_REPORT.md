# Stability and Regression Report (Phase 7.5.3D)

## Preserved
- Existing Phase 7.5.1/7.5.2/7.5.3A/7.5.3C tests/code preserved; no tests deleted/weakened.
- Reverted unstable BHO lifecycle/auto-connect experiment (`1cc630f`/`1b1b1a3`) with `baec7ed` to restore Phase75 stability.

## CI (actual)
- Phase75 (BHO/router/IPC compile+unit tests, x86+x64): https://github.com/Playerz-4/ie-reborn/actions/runs/51602007484 SUCCESS (commit `baec7ed`).
- Phase75C (CEF host runtime + authenticated IPC smoke, sandbox ON, x86+x64): https://github.com/Playerz-4/ie-reborn/actions/runs/51602007584 SUCCESS (commit `baec7ed`).
- Failed intermediate runs during 7.5.3D integration (fixed/reverted): Phase75 51597165552 (test crash after BHO lifecycle change), Phase75C 51597165493 (CMake source path typo), Phase75 51598961633/51600702703 (same crash), then restored.

## Not tested (blocked/no environment)
- Genuine IE repeated navigation, tab multiplicity, real detach/reattach in IE.
- Renderer termination/reconnect under genuine IE-originated load.
- Memory/handle leak profiling in genuine IE process.

## Status: PARTIAL
