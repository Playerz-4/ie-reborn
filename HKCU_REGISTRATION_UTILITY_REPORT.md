# HKCU Registration Utility Report (Phase 7.3C.1)

## Artifact (source)
- `Development/Phase73/src/tools/Phase73RegTest.cpp` (built by CI as `Phase73RegTest.exe` target)

## Behavior
- Commands: `plan <bho|docobj> <dll-path>`, `apply <bho|docobj> <dll-path>`, `cleanup <bho|docobj> <dll-path>`
- Prints planned HKCU keys/values before apply.
- Requires explicit typed confirmation (`YES`) before apply/cleanup.
- Writes only HKCU keys:
  - `HKCU\Software\Classes\CLSID\{CLSID}` (+ InprocServer32)
  - For BHO only: `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}`
- Never writes HKLM. No admin elevation. No Protected Mode bypass.
- Writes local log `phase73c1-registration-log.txt` on apply.

## Safety
- No auto-run. Not executed in this session.
- Cleanup deletes only its own HKCU CLSID/BHO keys.

## Not tested
- Actual runtime execution against genuine IE (blocked/unverified; no explicit per-test registration authorization).