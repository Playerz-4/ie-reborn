# Windows Server 2022 Test Setup (Phase 7.5.3G)

## Environment (proven by Phase 7.5.3F)
- GitHub-hosted `windows-2022` runner, Windows Server 2022 Datacenter 10.0.20348 x64.
- IE11 x64 present and launchable; InternetExplorer.Application COM activatable.
- Run evidence: https://github.com/Playerz-4/ie-reborn/actions/runs/51612429241

## Planned setup (dry-run)
- Workflow: `.github/workflows/test-phase753g-bho-registration.yml`
- Default mode: DRY RUN (no registry writes). Input `authorize_hkcu_disposable_runner=YES` required for any HKCU writes.
- Downloads CI-built Phase75 artifact (default run 51602007484), verifies SHA256/exports/machine, runs CoCreateInstance (expected REGDB_E_CLASSNOTREG), prints proposed keys.
- Authorized mode (only after explicit user authorization): writes HKCU keys only, tests CoCreateInstance+QI, then rolls back keys (always).

## Safety
- Disposable runner only. No school laptop. No HKLM. No policy/ASR/UAC bypass. Stop/report on ASR block.
