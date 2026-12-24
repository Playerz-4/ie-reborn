# Protected Mode / EPM Compatibility (Phase 7.5.3H)

## Observed Jade behavior (architectural)
- Adds HKLM Low Rights ElevationPolicy entries for its own broker/shell executables (per-arch GUIDs). This allows IE low-integrity context to launch specific trusted broker executables; it is not a PM/EPM disable.
- Conditionally registers AppContainer compatibility category (`CATID_AppContainerCompatible`) only when local validation marker/build checks pass (`EpmValidated` + supported build). Not unconditional.
- README notes LocalLow profile/log handling for Protected Mode.

## ReB0rn constraints
- Do NOT disable Protected Mode or Enhanced Protected Mode.
- Do NOT change security policies.
- Do NOT declare ReB0rn AppContainer-compatible without testing.
- No sandbox disable (`--no-sandbox` forbidden).

## Current ReB0rn status
- CEF host runs with sandbox ON (Phase 7.5.3C).
- No elevation policy / AppContainer category / PM-EPM compatibility changes implemented or tested.
- Genuine IE BHO loading not observed; PM/EPM/add-on policy may be relevant but unproven.

## Safe next steps (after authorization/planning)
- Read-only inventory on disposable runner: IE zones/Protected Mode/EPM settings, add-on enablement state, BHO loading policy.
- If needed, test only ReB0rn-owned elevation policy entries for ReB0rn helper executables in disposable runner with explicit authorization and rollback.
- AppContainer category only after real compatibility validation on target Windows builds.
