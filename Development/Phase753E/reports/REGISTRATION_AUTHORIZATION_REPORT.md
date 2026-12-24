# Registration Authorization Report (Phase 7.5.3E)

## Authorization status
- **NOT AUTHORIZED.** No registry modification performed.

## Exact HKCU keys requested (only after explicit authorization)
For one selected architecture/DLL at a time (example: x64):

1. `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`
   - Default value: `IE Reborn BHO (Phase 7.5)` (COM class name)
2. `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}\InprocServer32`
   - Default value: absolute DLL path (e.g. `%LOCALAPPDATA%\IE-Reborn\Phase75BhoSkeleton.dll`)
   - `ThreadingModel` (REG_SZ): `Apartment`
3. `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`
   - Default value: `IE Reborn BHO` (IE BHO discovery)

For x86 IE on 64-bit Windows, use 32-bit registry view / `HKCU\Software\Classes\WOW6432Node\CLSID\...` equivalent as appropriate for the target.

## Purpose
- (1)/(2) allow COM to locate and load the in-proc BHO class by CLSID.
- (3) allow IE to discover/load the BHO.

## DLL/artifact identity
- Current BHO: `Phase75BhoSkeleton.dll` built from `Development/Phase75` (CI run 51602007484). x64 machine 0x8664, x86 machine 0x014C. Exports: DllGetClassObject/DllCanUnloadNow/DllMain.

## Rollback
- Delete `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (and Wow6432Node variant if created).
- Delete `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`.
- Close/restart IE processes. Verify keys absent.

## Safety constraints
- No HKLM. No machine-wide registration. No policy/Defender/ASR/UAC bypass. No repeated execution if ASR blocks DLL.

## Explicit authorization needed
A human/admin must explicitly authorize: (a) the exact DLL path + architecture to register, (b) HKCU-only key creation listed above, (c) running a single controlled IE/COM activation test after registration, (d) stopping if Defender/ASR blocks.
