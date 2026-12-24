# Windows Server 2022 Environment Report (Phase 7.5.3F)

## Source (actual)
- GitHub Actions run: https://github.com/Playerz-4/ie-reborn/actions/runs/51612429241
- Workflow: .github/workflows/test-phase753f-ie11.yml (read-only)
- Runner: windows-2022 (ImageOS=win22, ImageVersion=20261213.394.1)

## OS
- Microsoft Windows Server 2022 Datacenter
- Version 10.0.20348, Build 20348, 64-bit

## IE components (actual)
- C:\Program Files\Internet Explorer\iexplore.exe exists, FileVersion 11.00.20348.1
- C:\Program Files (x86)\Internet Explorer\iexplore.exe exists, FileVersion 11.00.20348.1
- C:\Windows\System32\ieframe.dll exists, 11.00.20348.3207
- C:\Windows\SysWOW64\ieframe.dll exists, 11.00.20348.5866
- Optional feature: Internet-Explorer-Optional-amd64 = Enabled

## BHO/IE registry (read-only)
- HKCU BHO key: does not exist
- HKLM BHO key exists (CLSID {1FD49718-1D00-4B19-AF5F-070AF6D5D54C}, {3a32fd34-86aa-4d17-9d15-ee069d53f9dc})
- HKLM WOW6432Node BHO key exists (same two CLSIDs)
- ReB0rn CLSID {D7A4B8C1-6D31-4F2A-9E55-100000000001} not registered (CoCreateInstance -> 0x80040154)

## Notes
- Disposable runner only; no local school machine modified.
- No registry writes performed.
