# Add-on Flags Implementation Report
- Implemented in `RebornIeRegistration.ps1`.
- Behavior: inspects HKCU `Ext\Settings\{CLSID}` for BHO and DocObject separately; records existence/type/value; backs up before change; clears Flags value only with explicit `-ClearRebornAddonFlags`; never touches unrelated CLSIDs; never deletes whole Settings key; never modifies other users.
- Normal install does not clear Flags unless explicit opt-in.
- Reports distinguish: no flags value / preserved / cleared-explicit-opt-in / restored (see backup/restore report).
