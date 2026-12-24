# Genuine IE Process Verification (Phase 7.5.3E)

## Actual attempts
- x64 IE path: `C:\Program Files\Internet Explorer\iexplore.exe` exists, version 11.00.26100.9168.
- x86 IE path: `C:\Program Files (x86)\Internet Explorer\iexplore.exe` exists, version 11.00.26100.9168.
- Launch `iexplore.exe about:blank` (x64): process not observed after 3s (likely Edge handoff on Win11). Not treated as IE BHO activation.
- Launch `iexplore.exe -Embedding` (x64): process PID 27228 observed running; terminated after observation.
- Launch `iexplore.exe -Embedding` (x86): process not observed after 2s.

## Result
- Genuine IE executable is present and x64 embedding mode can produce an observed process.
- No evidence of BHO loading (BHO not registered; no module/log capture possible without registration).
