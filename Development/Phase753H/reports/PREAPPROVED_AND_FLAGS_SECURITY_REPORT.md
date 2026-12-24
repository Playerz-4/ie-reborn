# PreApproved and Add-on Flags Security Report (Phase 7.5.3H)

## PreApproved
- Location observed in Jade: `HKLM\Software\Microsoft\Windows\CurrentVersion\Ext\PreApproved\{CLSID}`.
- Purpose (high-level): IE extension pre-approval/compatibility mechanism; can influence whether IE treats an extension as pre-approved.
- Security implications: modifying PreApproved changes trust/approval surface for that CLSID. Must be limited to ReB0rn's own CLSIDs, disposable-runner testing only when authorized, with rollback.
- ReB0rn stance: do NOT use as general security bypass; do NOT apply on school/user machines; do NOT set without explicit authorization.

## Add-on Flags (HKCU Ext\Settings)
- Location observed in Jade: `HKCU\Software\Microsoft\Windows\CurrentVersion\Ext\Settings\{CLSID}\Flags`.
- Observed Jade behavior: deletes Flags value for its own BHO/control CLSIDs during registration.
- Risk: user-profile-specific add-on state; deleting/resetting may alter user preference/disable state.
- ReB0rn rule (mandatory): never blindly delete or reset existing user preferences. Any experimental reset only in explicitly authorized disposable test environment, with previous value recorded and restored.

## Decision
- No PreApproved/Flags writes performed.
- Any future experiment requires separate explicit authorization listing exact keys/values and rollback plan.
