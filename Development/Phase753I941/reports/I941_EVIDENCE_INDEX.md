# Phase 7.5.3I.9.4.1 — Evidence Index

## Scope
Stage 1 fix + authorized X1 debug rerun. No registry/security/account changes.

## Inspected evidence
- `Development/Phase753I94/Rerun/51939448510/*` (prior X1)
- `Development/Phase753I94/src/IntegrationAgent/main.cpp` (defect)
- `Development/Phase753I941/Rerun/51947392482/*` (debug rerun)

## Code changes
- `Development/Phase753I94/src/IntegrationAgent/main.cpp` — timer-id dispatch fix, structured logging/heartbeat/milestones/shutdown; post-rerun BeforeNavigate2 arg parsing fix (URL=rgvarg[5], Flags=rgvarg[4], TargetFrameName=rgvarg[3]).

## Workflow
- `.github/workflows/test-phase753i941-x1-debug-rerun.yml` (dispatched; gated by exact auth).

## Rerun evidence (run 51947392482)
- `phase753i941-build/i94_hashes.json` (x64/x86 SHA256)
- `phase753i941-runtime-x1/agent_case_a_runtime.log` — alive before IE, discovered PID 8112 iexplore.exe, Advise success, BeforeNavigate2/NavigateComplete2/DocumentComplete events.
- `phase753i941-runtime-x1/agent_case_b_runtime.log` — IE-before-agent attach and BeforeNavigate2.
- `phase753i941-runtime-x1/timeline.txt`, `nav.log`, `shell_windows_case_a.txt`, `iexplore_processes.txt`, `identity.txt`, `whoami_groups.txt`.

## Test/validation results
- `Development/Phase753I941/scripts/Stage1Validation.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS
