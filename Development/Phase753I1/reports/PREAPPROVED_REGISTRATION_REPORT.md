# PreApproved Registration Report (Phase 7.5.3I.1, read-only prep)

## Status
NOT EXECUTED (no registry writes authorized).

## Planned (if explicitly authorized)
- Create temporary per-user key: HKCU\Software\Microsoft\Windows\CurrentVersion\Ext\PreApproved\{D7A4B8C1-6D31-4F2A-9E55-100000000001}
- BHO CLSID only. No DocObject.

## Constraints / caveats
- Experiment scope is HKCU-only (no HKLM). Standard PreApproved location is commonly documented under HKLM; HKCU effect is unknown and must not be assumed.
- Microsoft documentation marks PreApprovedAddons unattended setting as deprecated beginning with Windows 8.1. Key creation must not be interpreted as enablement or policy override.
- No claim of safety, no policy/Defender/PM/EPM/ASR bypass.

## Evidence to capture when authorized
- Key existed before? (read-only)
- Key created? exact path
- Observable runtime effect on IE BHO loading (separately reported)
- Rollback removal verified

Reference: https://learn.microsoft.com/en-us/windows-hardware/customize/desktop/unattend/microsoft-windows-ie-internetexplorer-preapprovedaddons
