# Phase 7.5.3I.9.4 — Evidence Index

## Scope
Stage 1 preparation only. Runtime X1 NOT executed. No registry writes, no security changes, no workflow dispatch.

## Prepared source files
- `Development/Phase753I94/src/IntegrationAgent/main.cpp` — ShellWindows discovery, IWebBrowser2 attach, DWebBrowserEvents2 Advise, message loop, logging.
- `Development/Phase753I94/src/IntegrationAgent/BrowserEventSink.h` — COM IDispatch sink (BeforeNavigate2/NavigateComplete2/DocumentComplete/NewWindow3/NavigateError/OnQuit).
- `Development/Phase753I94/src/Common/NavigationEvent.h` — normalized event/identity structures (not wired to production IPC).
- `Development/Phase753I94/CMakeLists.txt` — x86/x64 build targets.
- `Development/Phase753I94/tests/contracts_tests.cpp` — small contracts test.
- `Development/Phase753I94/scripts/Stage1Validation.ps1` — read-only source/workflow invariant validation.
- `Development/Phase753I94/workflows/phase753i94-external-ie-com-automation-x1.yml` — prepared workflow template (workflow_dispatch only; runtime job gated by exact authorization string).

## Prior evidence referenced
- `Development/Phase753I93/reports/ADMIN_FREE_IE_INTEGRATION_ALTERNATIVES.md`
- `Development/Phase753I93/reports/I93_EVIDENCE_INDEX.md`
- I.9 ETW rerun artifacts (`Development/Phase753I9/Rerun/*`)
- I.9.2/I.9.1 reports

## Documentation basis
- MS Learn: IShellWindows (exdisp.h) — enumerate Shell windows.
- MS Learn: IWebBrowser2 (exdisp.h).
- MS Learn: DWebBrowserEvents2 (exdisp.h) — BeforeNavigate2/NavigateComplete2/DocumentComplete/NewWindow3/OnQuit.
- MS Learn: IConnectionPoint/IConnectionPointContainer.

## Validation results
- `Development/Phase753I94/scripts/Stage1Validation.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS
- Workflow YAML: structural validation PASS (script); python yaml parser unavailable locally.

## Runtime evidence
- None (not authorized/executed).
