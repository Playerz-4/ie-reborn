# C++ Compile Report (Phase 7.3B)

## Environment (CI)
- GitHub Actions `windows-latest`, MSVC (VS 2022), CMake.
- Workflow: `.github/workflows/build-phase73-foundation.yml` (compile-only)

## Runs
- Initial run (failed): https://github.com/Playerz-4/ie-reborn/actions/runs/51289191618
- Passing run: https://github.com/Playerz-4/ie-reborn/actions/runs/51289514361 (ref `phase73b-com-foundation`, commit `f2aa8ac`)

## Failure found/fixed
- **Error:** `IOleCommandTarget` / `OLECMD` / `OLECMDF_*` / `OLECMDERR_E_NOTSUPPORTED` undeclared in `RebornDocObject.h/.cpp`.
- **Cause:** missing `#include <docobj.h>`.
- **Fix:** added `#include <docobj.h>` to `Development/Phase73/src/activex/RebornDocObject.h`.
- **Result after fix:** x86 and x64 compile succeeded.

## Outputs (passing run)
### x86
- `reborn_phase73_bho.lib` (52,534 bytes)
- `reborn_phase73_activex.lib` (55,334 bytes)
- `reborn_phase73_host.lib` (30,788 bytes)

### x64
- `reborn_phase73_bho.lib` (65,578 bytes)
- `reborn_phase73_activex.lib` (59,764 bytes)
- `reborn_phase73_host.lib` (78,792 bytes)

## Scope
- Compile-only static libraries. No linking to Vega, no registration, no install, no runtime tests.