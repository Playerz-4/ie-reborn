# Build guide

## Requirements

- Visual Studio 2022 C++ tools for **x64 and x86** (`MSVC v143`, `Windows 11 SDK`,
  ATL, C++ CMake tools). Visual Studio Code is fine as an editor, but it does not
  replace these tools.
- CMake 3.21+ (CMake 4.4.4 is already installed in this environment).

Automated winget installation was attempted twice and was canceled with exit code
`1602`. To install manually as Administrator:

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Install-BuildTools.ps1
```

Or install Visual Studio 2022 Community and select **Desktop development with C++**,
MSVC v143 x64/x86, Windows 11 SDK, C++ ATL x86/x64, and C++ CMake tools.
- CEF 156 standard distributions already extracted under:
  - `Development/cef/full64/`
  - `Development/cef/full86/`

## Build

```powershell
cd C:\Users\stum2017014310\IE-Reborn
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Build.ps1
```

For one architecture:

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Build.ps1 -Architecture x64
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Build.ps1 -Architecture x86
```

## Output

```
Development/build/stage/x64/
  IERebornBHO.dll
  IERebornBrowser.dll
  IERebornBrowser.exe       <- copy of CEF bootstrap.exe
  libcef.dll, *.pak, locales\...
Development/build/stage/x86/  <- same layout
Development/build/icons/      <- toolbar button icons
```

`IERebornBrowser.exe` is the sandboxed CEF host executable. The browser code lives in
`IERebornBrowser.dll`. Do not replace `libcef.dll` with a different CEF version.

## Before enabling

1. Build both architectures if you use both 32-bit and 64-bit IE.
2. Read `RECOVERY.md`.
3. Run `Test-IEReborn.ps1` only after `Enable-IEReborn.ps1` if you intend to launch IE.

The binaries are not code-signed in this workspace. Windows SmartScreen may warn on a
real machine; signing is required for distribution.
