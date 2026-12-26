# Phase 7.5.3I.9.4 — Evidence Index

## Scope
Stage 1 preparation + authorized X1 runtime attempt. No registry writes, no security changes, no BHO registration, no injection/hooks.

## Prepared source files
- `Development/Phase753I94/src/IntegrationAgent/main.cpp` — ShellWindows discovery, IWebBrowser2 attach, DWebBrowserEvents2 Advise, message loop, logging.
- `Development/Phase753I94/src/IntegrationAgent/BrowserEventSink.h` — COM IDispatch sink (BeforeNavigate2/NavigateComplete2/DocumentComplete/NewWindow3/NavigateError/OnQuit).
- `Development/Phase753I94/src/Common/NavigationEvent.h` — normalized event/identity structures (not wired to production IPC).
- `Development/Phase753I94/CMakeLists.txt` — x86/x64 build targets.
- `Development/Phase753I94/tests/contracts_tests.cpp` — small contracts test.
- `Development/Phase753I94/scripts/Stage1Validation.ps1` — read-only source/workflow invariant validation.
- `Development/Phase753I94/workflows/phase753i94-external-ie-com-automation-x1.yml` — prepared workflow template.
- `.github/workflows/test-phase753i94-external-ie-com-automation-x1.yml` — dispatched workflow (gated by exact authorization).

## Runtime X1 (authorized)
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51939448510 (windows-2022, success workflow, experiment inconclusive)
- Authorization: `YES_AUTHORIZE_PHASE753I94_EXTERNAL_IE_COM_AUTOMATION_X1_DISPOSABLE` (separate user authorization)
- Artifacts: `Development/Phase753I94/Rerun/51939448510/phase753i94-build/*`, `Development/Phase753I94/Rerun/51939448510/phase753i94-runtime-x1/*`
- Key evidence: `agent_runtime.log` (START + 1 ENUM_SCAN count=0 only), `shell_windows_two_windows.txt` (ShellWindows saw 2 IE windows), `iexplore_processes.txt` (genuine iexplore.exe x64 frame + x86 tabs), `identity.txt` (admin/high), `nav.log`, `ie_security_settings_readonly.json`, `hashes.txt`/`i94_hashes.json`.

## Prior evidence referenced
- `Development/Phase753I93/reports/ADMIN_FREE_IE_INTEGRATION_ALTERNATIVES.md`
- `Development/Phase753I93/reports/I93_EVIDENCE_INDEX.md`

## Documentation basis
- MS Learn: IShellWindows (exdisp.h), IWebBrowser2 (exdisp.h), DWebBrowserEvents2 (exdisp.h), IConnectionPoint/IConnectionPointContainer.

## Validation results
- `Development/Phase753I94/scripts/Stage1Validation.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS
