# PreApproved Implementation Report
- Implemented as registration capability in `RebornIeRegistration.ps1` for both CLSIDs (BHO and DocObject), per-arch path.
- Also supports verify/uninstall/rollback.
- Actual behavior: PreApproved key creation is NOT assumed to enable BHO on Windows Server 2022. Microsoft marks PreApprovedAddons unattended setting as deprecated starting Windows 8.1; runtime effect must be observed, not assumed.
- No security bypass, no policy override, no unsafe scripting/init changes.
- Runtime effect on WS2022: NOT TESTED (no authorized registry-write runtime test).

Reference: https://learn.microsoft.com/en-us/windows-hardware/customize/desktop/unattend/microsoft-windows-ie-internetexplorer-preapprovedaddons
