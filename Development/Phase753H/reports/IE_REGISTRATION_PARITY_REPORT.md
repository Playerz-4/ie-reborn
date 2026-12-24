# IE Registration Parity Report (Phase 7.5.3H)

## Status
- READ-ONLY AUDIT / DRY-RUN PLAN ONLY. No registry writes performed. Previous 7.5.3G authorization does not cover expanded registration.

## Proposed registration set (dry-run, for separate explicit authorization)

### A. COM class registration (per architecture)
For **BHO CLSID** `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (existing, preserved):
- `HKCR\CLSID\{BHO_CLSID}` default = "IE Reborn BHO"
- `HKCR\CLSID\{BHO_CLSID}\InprocServer32` default = absolute verified DLL path
- `HKCR\CLSID\{BHO_CLSID}\InprocServer32\ThreadingModel` = `Apartment`
- x86 and x64 views registered separately with matching-arch DLL.

For **DocObject CLSID** (new, separate; to be finalized in code before any registration):
- same COM class keys (InprocServer32 absolute path, Apartment), separate CLSID.
- DocObject-specific keys only after interface/activation design is implemented and verified.

### B. BHO discovery
- `HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{BHO_CLSID}`
- Jade sets `NoExplorer=1` (DWORD). Meaning (per observed behavior): marks BHO as not an Explorer-shell BHO in the same way; IE/BHO discovery context-specific. **Must be validated against Microsoft/IE behavior before adopting.** Proposed dry-run: record with and without in isolated tests only after authorization.

### C. Implemented Categories
- Jade registers BHO under `{31CAF6E4-D6AA-4090-A050-A5AC8972E9EF}`. Meaning not fully validated here; likely "implemented categories" used by IE/COM component categorization. **Do not add blindly.** Only add after confirming relevance to IE11 BHO loading for ReB0rn.

### D. PreApproved
- Jade registers BHO/control classes under `HKLM\Software\Microsoft\Windows\CurrentVersion\Ext\PreApproved\{CLSID}`.
- Security implication: can affect IE extension trust/approval behavior. Must not be used as security bypass. Only test in disposable runner with full rollback and explicit authorization.

### E. HKCU Ext Settings Flags
- Jade clears HKCU `...\Ext\Settings\{own CLSID}\Flags` for its own classes during install. This mutates per-user add-on state.
- ReB0rn rule: never blindly delete/reset existing user preferences. Any experimental reset only in explicitly authorized disposable environment, previous value recorded and restored.

### F. x86/x64
- Register x64 DLL in 64-bit registry view; x86 DLL in 32-bit registry view.
- BHO discovery may need matching view for host process bitness. Must test separately.

## Not authorized now
- No HKLM/HKCU writes on school laptop.
- No writes on runner until separate explicit authorization is given for this expanded set.
- Previous 7.5.3G HKLM experiment authorization was limited to that specific experiment and does not authorize PreApproved/category/Flags/ElevationPolicy/AppContainer/DocObject registration.

## Requested authorization (separate, explicit)
If desired, authorize a disposable-runner-only dry-run/experiment specifying exactly which keys from A-F may be written, for which arch, with rollback and evidence capture.
