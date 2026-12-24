# BHO COM Activation Results (Phase 7.5.3G)

## Authorized scope
- User explicitly authorized temporary HKCU-only registration on disposable GitHub-hosted windows-2022 runner only (Run A).
- User explicitly authorized temporary HKLM registration experiment on disposable GitHub-hosted windows-2022 runner only, with strict conditions (Run B). No school laptop. No policy/Defender/ASR/UAC/sandbox bypass. No unrelated registry keys.

## Run A - HKCU (authorized disposable runner)
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51620813607 (SUCCESS)
- Precheck CoCreateInstance: `0x80040154` (REGDB_E_CLASSNOTREG)
- Registration: HKCU CLSID + InprocServer32 (Apartment) + HKCU BHO key (temporary), x64 DLL
- Post-registration: `COCREATE_IUNKNOWN_HRESULT=0x00000000` (S_OK), `IUNKNOWN_PTR=nonzero`, `QI_IObjectWithSite_HRESULT=0x00000000` (S_OK)
- Rollback: `ROLLBACK_DONE=1`, `CLSID_EXISTS=False`, `BHO_EXISTS=False`

## Run B - HKLM (authorized disposable runner)
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51633005165 (SUCCESS)
- DLL verified before registration: `D:\a\ie-reborn\ie-reborn\build\phase75-x64\Release\Phase75BhoSkeleton.dll` (SHA256 `FFAC6122F8297F36EFA97C0EF575DCDE29BFEE6C77631B247D4A88E9D85FC64C`, MACHINE 0x8664, exports present)
- Registration (temporary): HKLM `Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` + InprocServer32 Apartment + HKLM `Browser Helper Objects\{...}` pointing to verified DLL
- Post-registration: `COCREATE_IUNKNOWN_HRESULT=0x00000000` (S_OK), `QI_IObjectWithSite_HRESULT=0x00000000` (S_OK)
- Rollback: `ROLLBACK_DONE=1`, `CLSID_EXISTS=False`, `BHO_EXISTS=False`

## Conclusion
- The current x64 `Phase75BhoSkeleton.dll` (real ReB0rn BHO implementation) is COM-activatable and exposes `IObjectWithSite` when registered under HKCU or HKLM on the disposable runner.
- This proves COM registration/activation only. It does NOT prove genuine IE BHO loading, SetSite invocation by IE, or BeforeNavigate2 event delivery.
