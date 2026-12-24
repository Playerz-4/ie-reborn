# BHO Registration Authorization Request (Phase 7.5.3G)

## STATUS: STOPPED BEFORE REGISTRY WRITE — EXPLICIT AUTHORIZATION REQUIRED

## Exact proposed temporary HKCU writes (disposable windows-2022 runner only)
Target DLL: CI-built x64 `Phase75BhoSkeleton.dll` (Phase75 run 51602007484, PE x64, exports DllGetClassObject/DllCanUnloadNow/DllMain). Copied to runner temp path.

Keys/values:
1. `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`
   - (Default) = `IE Reborn BHO (Phase 7.5)`
2. `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}\InprocServer32`
   - (Default) = `<absolute runner temp path to x64 Phase75BhoSkeleton.dll>`
   - `ThreadingModel` = `Apartment` (REG_SZ)
3. `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`
   - (Default) = `IE Reborn BHO`

## What this tests
- (1)+(2): COM class registration / CoCreateInstance activation.
- (3): IE BHO discovery (empirical; may or may not be honored).
- Separate outcomes will be reported.

## Rollback (automatic in workflow; manual commands)
- `Remove-Item -Path "HKCU:\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}" -Recurse -Force`
- `Remove-Item -Path "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}" -Recurse -Force`

## Boundaries
- Disposable GitHub-hosted windows-2022 runner only.
- No school laptop modification.
- No HKLM writes.
- No Defender/ASR/UAC/policy bypass.
- Stop on ASR/Defender block.

## Requested explicit authorization
Reply with: **"Authorized for temporary HKCU-only registration on GitHub-hosted windows-2022 runner only"** to proceed. Any other response = no registry writes.
