# Phase 7.5.3I.9.5 — Evidence Index (Stage 1)

## Scope
Stage 1 implementation/preparation only. No runtime executed. No registry/security/account changes.

## Source / implementation
- `Development/Phase75/src/ipc/CefHostIpcBridge.h/.cpp` (opt-in external-ticket creation mode; default behavior unchanged)
- `Development/Phase75/tests/external_agent_ipc_tests.cpp` (new test)
- `Development/Phase75/CMakeLists.txt` (adds external-agent IPC test target)
- `Development/Phase753I95/src/RebornIeIntegrationAgentI95.cpp` (external agent + IPC forwarder)
- `Development/Phase753I95/src/IpcHostSmoke.cpp` (authenticated IPC host smoke)
- `Development/Phase753I95/src/LoggingBridge.h`
- `Development/Phase753I95/src/AgentIpcBridge.h`
- `Development/Phase753I95/CMakeLists.txt`

## Reused existing IPC/auth
- `Development/Phase75/src/ipc/IpcServer.*`, `IpcClient.*`, `IpcAuth.*`, `IpcCrypto.*`, `IpcIdentity.*`, `IpcProtocol.*`, `IpcBootstrap.*`, `NamedPipe.*`
- `Development/Phase75/src/router/NavigationRouter.*`

## Workflow (prepared, not dispatched)
- `Development/Phase753I95/workflows/phase753i95-authenticated-ipc-runtime.yml` (gate `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE`)

## Validation
- `Development/Phase753I95/scripts/Stage1Validation.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS
- Local MSVC builds/tests: not run in this shell (no MSVC). CI workflow configured to build+run.

## Runtime
- Not authorized/executed.
