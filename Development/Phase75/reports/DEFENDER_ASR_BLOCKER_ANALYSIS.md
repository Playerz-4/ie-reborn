# Defender ASR Blocker Analysis (Phase 7.5.1)

**Date:** 2026-12-23
**Source:** Windows Defender Operational log (Event ID 1121), read-only query

## Confirmed evidence (Event 1121)

Observed relevant events (user `SESE\stum2017014310`, process `powershell.exe`):

- 2026-12-23 13:48:48.886Z (local log shown 1:48:48 PM) — Rule `01443614-CD74-433A-B99E-2ECDC07BFC25`, Path `C:\Users\stum2017014310\IE-Reborn\Development\build\gh-51298984268\x86\Phase73RegTest.exe`, Process Name `C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe`
- 2026-12-23 13:48:48.665Z — same rule, Path `C:\Users\stum2017014310\AppData\Local\IE-Reborn\bin\x86\Phase73RegTest.exe`
- 2026-12-23 13:48:42.337Z — same rule, Path `C:\Users\stum2017014310\AppData\Local\IE-Reborn\bin\x86\Phase73RegTest.exe`

Also observed (unrelated to IE Reborn binaries): rule `9E6C4E1F-7D60-472F-BA1A-A39EF669E4B2` blocking `lsass.exe` -> `svchost.exe` operation (SYSTEM).

## Interpretation (confirmed vs hypothesis)

- **Confirmed:** ASR rule `01443614-CD74-433A-B99E-2ECDC07BFC25` blocked execution/operation involving `Phase73RegTest.exe` when launched via PowerShell.
- **Confirmed:** The block affects local test execution of the registration helper binary (not compilation; CI builds were separate).
- **Hypothesis (not proven):** the same policy may block future Phase75 registration/helper DLL load/activation tests depending on rule scope.
- **Not observed:** no 1121 event for `Phase75BhoSkeleton.dll`/Phase75 tests in this query.

## Required handling

No Defender/ASR disablement, no exclusions, no bypass, no rename/evasion. Treat as blocker for local activation/registration-helper testing until IT policy allows authorized test.
