# IE Registration Manifest
- Tool: `Development/Phase753I/registration/RebornIeRegistration.ps1` (safe by default; no writes without explicit authorization flags).
- Supports: Manifest, Verify, Install, Repair, Uninstall/Rollback; x86/x64.
- Registers (when explicitly authorized): BHO CLSID COM + InprocServer32 + Apartment; DocObject CLSID COM + InprocServer32 + Apartment; BHO discovery key; NoExplorer=1 (investigated/justified as IE discovery marker, runtime effect still to be evidenced); Implemented Category `{31CAF6E4-D6AA-4090-A050-A5AC8972E9EF}` for BHO; PreApproved keys for BHO and DocObject.
- Flags: inspect/backup/restore; explicit opt-in clear only (`-ClearRebornAddonFlags`) for ReB0rn CLSIDs only.
- No writes performed in this phase.
