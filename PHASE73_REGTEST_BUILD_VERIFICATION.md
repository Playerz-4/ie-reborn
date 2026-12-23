# Phase73RegTest Build / Provenance Verification

## CI build
- Workflow: .github/workflows/build-phase73-foundation.yml (build + export/package only; no COM registration)
- Run: 51298984268 (phase73c3-bho-runtime), PASS (x86+x64)

## Local artifact (downloaded)
- Path: Development\build\gh-51298984268\x86\Phase73RegTest.exe
- Size: 48128 bytes (matches copied %LOCALAPPDATA%\IE-Reborn\bin\x86\Phase73RegTest.exe)
- SHA256: previously recorded as 5798A4519D2D17DCF09602E2682807FF35FE06294B3377D8C2D746D050B23F92 during prep copy; live re-hash blocked by Defender ASR read control (Event 1121) on this device.
- Signature: not verifiable (read blocked / CI artifact unsigned).

## Companion x86 BHO DLL (verified readable)
- Local: %LOCALAPPDATA%\IE-Reborn\bin\x86\RebornBHO.dll
- SHA256: A5225193FCE839DEF2C4DB6102D2FD98AF529BB7434A7A7B698C44592219CBA8 (matches expected)
- CI copy SHA256 differs? (CI x86 RebornBHO.dll in 51298984268 folder: B1B2C4BAB2D7B85FCFA997B92D5B5098C98547EAD04AA941EBA593528DBA3B2C) — NOTE: local DLL was copied from earlier CI run 51295073207 (verified). Do not mix runs; use the verified 51295073207 BHO DLL.

## Execution test
- Phase73RegTest.exe plan bho <dll>: **BLOCKED** by Defender ASR (Event 1121) — Access denied. No registry writes.

## Conclusion
Build/provenance is traceable to CI, but the unsigned exe cannot be executed or re-inspected on this IT-managed device under current ASR policy.
