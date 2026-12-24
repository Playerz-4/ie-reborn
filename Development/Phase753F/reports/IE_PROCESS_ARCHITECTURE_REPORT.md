# IE Process Architecture Report (Phase 7.5.3F)

## Observed
- x64 iexplore.exe path launched successfully in `-Embedding` and normal mode on windows-2022 (PIDs 6880/6512). Process path confirms 64-bit Program Files binary.
- x86 iexplore.exe path exited with code 1 in this audit; no running process captured.

## Limitation
- Workflow jobs were labeled x64/x86 by target executable but both ran under default 64-bit PowerShell on the same runner. A true 32-bit COM/BHO activation test requires a 32-bit host/process.

## Next test needed
- Dedicated 32-bit process launch/COM test (e.g. SysWOW64 PowerShell/cscript or custom 32-bit host) on runner, read-only/authorized as appropriate.
