# Vega Host / IPC / Navigation Test Report (Phase 7.3D)

## Python tests (local)
Command: `py -3 -m unittest tests.test_router tests.test_tickets tests.test_bridge_messages tests.test_ipc_policy tests.test_bridge_policy` (in `Development/Phase73`)
Result: **30 tests PASS** (19 existing + 11 new).
Coverage includes: router/tickets/bridge messages, scoped pipe name, identity match/mismatch, ticket valid/expired/replay/mismatch, timeout guard, invalid bridge message/type.

## C++ source-level host tests (CI)
Target: `Phase73HostTests.exe` (`tests/host_tests.cpp`), linked with `reborn_phase73_host`.
CI workflow: `.github/workflows/build-phase73-foundation.yml`, run **51307077191** PASS (x86 + x64, commit `51d53ca`).
Result: `phase73_host_tests_ok` on both x86 and x64 (`host-tests-x86.log`, `host-tests-x64.log`).
Coverage: lifecycle state transition allow/deny, no-binary start refusal (`NotConfigured`), navigation rejection on non-running renderer, sandbox-off config rejection.

## CI compile/export validation
- Runs 51306670354 and 51307077191: x86 + x64 build PASS; DLL exports verified (`DllCanUnloadNow`, `DllGetClassObject`, `DllRegisterServer`, `DllUnregisterServer`). No registration on runners.

## Tests NOT run / NOT possible
- Real Vega renderer startup/crash/termination tests (no verified binary).
- Live named-pipe IPC transport, ACL, message framing, or real timeout tests (source-level policy only).
- Genuine IE DocObject embedding / end-to-end navigation (Phase 7.3C blocked by Defender ASR).
