# Phase 7.5.3I.9.4.2 — Evidence Index

## Scope
Authorized runtime executed. No registry/security/account changes.

## Run
- https://github.com/Playerz-4/ie-reborn/actions/runs/51952900712
- Ref: `phase75-ie-integration` @ `4e58349`
- Auth: `YES_AUTHORIZE_PHASE753I942_X1_FINAL_ACCEPTANCE_DISPOSABLE`

## Evidence
- `Development/Phase753I942/Rerun/51952900712/phase753i942-build/i94_hashes.json`
- `Development/Phase753I942/Rerun/51952900712/phase753i942-runtime/timeline.txt`
- `Development/Phase753I942/Rerun/51952900712/phase753i942-runtime/identity.txt`, `whoami_groups.txt`, `standard_user_status.txt`
- `Development/Phase753I942/Rerun/51952900712/phase753i942-runtime/ie_security_settings_readonly.json`
- `Development/Phase753I942/Rerun/51952900712/phase753i942-runtime/x64_case_a_runtime.log` (alive-before-IE, attach, correct BeforeNavigate2 URLs, NC2/DC, 2 windows, OnQuit, restart rediscovery)
- `Development/Phase753I942/Rerun/51952900712/phase753i942-runtime/x64_case_b_runtime.log` (IE-before-agent)
- `Development/Phase753I942/Rerun/51952900712/phase753i942-runtime/x86_case_a_runtime.log` (x86 agent, correct events)
- `Development/Phase753I942/Rerun/51952900712/phase753i942-runtime/x86_case_b_runtime.log` (x86 agent, IE-before-agent)
- ShellWindows/process snapshots: `x64_case_a_shellwindows.txt`, `x64_two_windows.txt`, `x64_after_close.txt`, `x64_after_restart.txt`, `x64_case_a_iexplore.txt`, `x64_case_b_shellwindows.txt`, `x86_case_a_shellwindows.txt`, `x86_case_a_iexplore.txt`.

## Validation
- `Development/Phase753I942/scripts/Stage1Validation.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS
