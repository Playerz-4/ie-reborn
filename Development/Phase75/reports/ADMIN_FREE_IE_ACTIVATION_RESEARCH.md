# Admin-Free IE Activation Research (Phase 7.5.3B)

## Scope / constraints
- Branch: `phase75-ie-integration` (Phase 7.5.3A baseline `7b69282`).
- This phase performed **no** registry writes (HKCU/HKLM), no admin/UAC/ASR/policy bypass, no IE launch automation requiring policy changes.
- Evidence sources: local read-only OS/registry inspection, existing Phase 7.5/7.5.1/7.5.2/7.5.3A code and CI, Microsoft-documented COM/IE behavior.

## Local environment (read-only)
- `iexplore.exe` present: `C:\Program Files\Internet Explorer\iexplore.exe` and `C:\Program Files (x86)\Internet Explorer\iexplore.exe` (11.00.26100.9168).
- `ieframe.dll` present: System32/SysWOW64 (11.00.26100.8117 / 11.00.26100.9549).
- HKCU `...\Explorer\Browser Helper Objects` exists (contains unrelated CLSID). HKLM BHO keys exist (x64 and WOW6432Node). ReB0rn CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` not registered in HKCR.
- IE frame/feature-control policies present on machine (school-managed environment possible); no policy modifications attempted.

## Candidate admin-free mechanisms

### A. HKCU per-user COM registration
- **Mechanism:** Register CLSID/InprocServer32 and BHO key under `HKCU\Software\Classes\...` and `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}`.
- **Admin required:** No (HKCU writable by standard user).
- **Registry modifications required:** Yes (HKCU). Prohibited this phase; no attempt made.
- **IE support:** IE/Explorer BHO loading is historically registry-driven; HKCU BHO registration is commonly supported for per-user BHOs, but must be verified on target OS/policy. x86/x64 depend on matching bitness and WOW6432Node/registry view.
- **Policy/ASR risk:** Defender ASR previously blocked `Phase73RegTest.exe` (rule `01443614-CD74-433A-B99E-2ECDC07BFC25`), indicating security controls can block related workflows. Group policy can disable BHOs/extensions.
- **Result:** FEASIBLE IN PRINCIPLE, **BLOCKED** in this phase by no-HKCU-write constraint and lack of explicit authorization.

### B. Registration-free COM (RegFree COM) via manifests
- **Mechanism:** Client process activation context declares COM class; COM resolves DLL without registry.
- **Admin required:** No.
- **Registry modifications required:** No.
- **Works for our DLL in isolated harness:** **YES** (see `Phase75RegFreeComTests`, CI x86+x64): activation-context manifest allowed `CoCreateInstance` of ReB0rn CLSID and QI for `IObjectWithSite`/`IOleCommandTarget` with no HKCR registration.
- **Works for IE BHO discovery:** **NO / NOT SUPPORTED for this use.** IE (iexplore.exe) is the host process and enumerates BHOs from registry BHO keys; we cannot modify iexplore.exe manifest or its activation context. Reg-free COM does not make IE discover an arbitrary BHO.
- **DocObject use:** Also not sufficient to make IE load a custom DocObject without registration/mime association mechanisms that require registry.
- **Result:** PASS for isolated client-process activation; **BLOCKED** as an admin-free IE BHO/DocObject activation method.

### C. BHO activation through supported IE mechanisms
- **Supported mechanism:** COM-registered BHO under BHO registry key (HKLM machine-wide or HKCU per-user) loaded by IE.
- **Admin-free supported path:** HKCU per-user registration only (requires HKCU writes; blocked this phase).
- **Result:** No supported admin-free, no-registry-write BHO activation method identified.

### D. ActiveX DocObject activation through supported IE mechanisms
- **Supported mechanism:** COM DocObject/Active Document registration (CLSID, DocObject registry flags, file/mime/protocol association as applicable) and IE/Explorer hosting.
- **Admin-free supported path:** Potentially HKCU per-user COM registration for class, but still requires registry modifications and explicit authorization; IE document-binding behavior is more complex than BHO loading.
- **Result:** No supported admin-free, no-registry-write DocObject activation method identified.

## Conclusion
- **No supported admin-free, no-registry-write method exists to make genuine IE discover/load this BHO or DocObject.**
- Closest viable architecture (requires explicit authorization, not performed): HKCU per-user COM + BHO registration for x86/x64 with strict rollback, on a machine where ASR/policy allows the DLL; or an out-of-process broker with a supported user-level IE extension model (none available for modern protected IE). The only realistic supported path for genuine IE BHO loading remains HKCU registration (admin-free but registry-writing) or HKLM (admin-required).
