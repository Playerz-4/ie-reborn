# The original Internet Explorer 11 files

## Provenance

| | |
|---|---|
| Source | `https://file.garden/adqRcT8ZxlwaPfeT/ie11.zip` |
| Stored at | `Original/ie11.zip` |
| SHA-256 | `8559f6f1f837dd63d978388a744e6161daf04ca740ffaea77883ee685028a2cd` |
| Recorded at | `Original/SHA256SUMS.txt` |
| Extracted to | `Original/ie11/` (not tracked by git) |
| Archive size | 1,260,923 bytes, 22 entries, 2,587,842 bytes uncompressed |

`Original/ie11.zip` is stored byte for byte as it was downloaded. The
extracted copy lives in a git-ignored directory and is reproduced from the
archive at any time:

```powershell
Expand-Archive -Path Original\ie11.zip -DestinationPath Original -Force
```

`Build/Validate-SourceTree.ps1` recomputes the SHA-256 of the archive on
every CI run and fails the build when it does not match the recorded value,
so a modified archive can not pass unnoticed.

## How the archive was verified

* `unzip -t` — "No errors detected in compressed data of ie11.zip"; every
  one of the 22 members passes its CRC-32 check.
* `python3 -c "import zipfile; zipfile.ZipFile('ie11.zip').testzip()"` —
  returns `None`, meaning no member is corrupt.
* The member list was read and every entry was classified.
* Every executable and DLL was parsed with
  `Development/scripts/inspect-pe.py`, a read-only PE parser that reports the
  machine type, subsystem, image base, section table, import table, export
  table and version resource. The parser never writes to its input.

## What is in the archive

```
ie11/
├── ExtExport.exe        81,920   x64  GUI  extension export helper
├── IEShims.dll         434,176   x64  DLL  Application Compatibility redirector
├── hmmapi.dll           73,728   x64  DLL  MAPI / mailto: protocol handler
├── iediagcmd.exe       540,672   x64  CUI  managed diagnostics tool
├── ieinstal.exe        331,776   x64  GUI  installer helper
├── ielowutil.exe       245,760   x64  GUI  low integrity helper
├── iexplore.exe        846,280   x64  GUI  the browser bootstrap
├── images/bing.ico       5,430         interface icon resource
├── SIGNUP/install.ins      452         branding and setup metadata
├── ar-SA/  en-GB/  en-US/ *.mui        localised UI strings
```

All binaries are **x64 only**. There is no 32-bit copy, so a browser add-in
still has to be produced for both architectures.

### PE facts

| File | Machine | Subsystem | Image base | Kind |
|---|---|---|---|---|
| `iexplore.exe` | AMD64 | `WINDOWS_GUI` | `0x140000000` | EXE |
| `ieinstal.exe` | AMD64 | `WINDOWS_GUI` | `0x140000000` | EXE |
| `ielowutil.exe` | AMD64 | `WINDOWS_GUI` | `0x140000000` | EXE |
| `iediagcmd.exe` | AMD64 | `WINDOWS_CUI` | `0x140000000` | EXE |
| `ExtExport.exe` | AMD64 | `WINDOWS_GUI` | `0x140000000` | EXE |
| `IEShims.dll` | AMD64 | `WINDOWS_GUI` | `0x180000000` | DLL |
| `hmmapi.dll` | AMD64 | `WINDOWS_GUI` | `0x180000000` | DLL |

Every binary was linked with MSVC **14.38** (Visual Studio 2022 17.8).
`iexplore.exe` has `DllCharacteristics = 0xC160` (dynamic base, high entropy
VA, NX compatible, terminal server aware, control flow guard).

## Executables and their dependencies

### `iexplore.exe` — the browser bootstrap

Imports `KERNEL32`, `USER32`, `ADVAPI32`, `msvcrt`, three
`api-ms-win-downlevel-*` API sets and **`iertutil.dll`** (by ordinal:
650, 791, 797, 701, 796, 798, 793, 594, 398, 597).

It does **not** import `ieframe.dll`, `mshtml.dll`, `urlmon.dll` or
`wininet.dll`. `DelayLoadFailureHook` and `ResolveDelayLoadedAPI` are
imported, so the engine is resolved dynamically at run time.

**This is the decisive architectural fact: the archive contains the
bootstrap, not the browser engine.** The engine (`ieframe.dll`,
`mshtml.dll`) and the legacy network stack (`urlmon.dll`, `wininet.dll`) are
Windows component-store components and are protected.

### `hmmapi.dll` — the URLMon and WININET dependency

Exports `AddService`, `RemoveService`, `DllRegisterServer`,
`DllUnregisterServer`, the MAPI entry points (`MAPILogon`, `MAPISendMail`,
`MAPIFindNext`, …) and the shell integration points
**`MailToProtocolHandler`** and **`OpenInboxHandler`**.

Imports:

* **`urlmon.dll!CreateUriFromMultiByteString`**
* `WININET.dll!GetUrlCacheConfigInfoA`
* `SHELL32.dll!ShellExecuteA`, `SHLWAPI.dll`, `USER32.dll!MessageBoxA`

### `ieinstal.exe` — installer and Authenticode verification

Imports:

* **`urlmon.dll`**: `CompatFlagsFromClsid`, `Extract`,
  `CoInternetCreateSecurityManager`, `CoInternetSetFeatureEnabled`,
  ordinals 519 and 107
* **`WINTRUST.dll`**: `CryptCATAdminAcquireContext`,
  `CryptCATAdminAddCatalog`, `CryptCATAdminReleaseContext`,
  `CryptCATAdminReleaseCatalogContext` — Authenticode catalogue checks
* **`AUTHZ.dll`**: `AuthzAccessCheck`, `AuthzInitializeContextFromSid`, …
* `ole32.dll`: the COM class factory and security setup
* `iertutil.dll`, `RPCRT4.dll`, `ADVAPI32.dll`

### `ielowutil.exe` — the low integrity helper

Imports `WININET.dll!InternetGetCookieExW` and `InternetSetCookieExW`: it is
the helper that lets a low-integrity process talk to the cookie store of a
higher-integrity one. It also imports `ole32.dll` for COM.

### `IEShims.dll` — Application Compatibility

Exports `AcRedirNotify`, `AcRedirNotifySetEnabled`, `AcRedirSetEnabled`,
`IEShims_AdminCheckAndLaunch`, `IEShims_CreateWindowEx`,
`IEShims_GetOriginatingThreadId`, `IEShims_InDllMainContext`,
`IEShims_Initialize`, `IEShims_SetRedirectRegistryForThread`,
`IEShims_Uninitialize`.

This is the URL redirection layer that makes legacy applications keep
working with modern URLs. It is an operating system feature and stays the
operating system's job.

### `iediagcmd.exe` — diagnostics

Imports `mscoree.dll`, so it is a managed (.NET) tool. It is a support
utility, not part of the browser.

### `ExtExport.exe` — extension export helper

Imports `iertutil.dll` and `SHELL32.dll`. Chromium's own extension loader
replaces it in IE Reborn.

## Interface resources

* `images/bing.ico` — the Bing icon used by the original interface.
* `*.mui` — the localised UI strings for `iexplore.exe` and `ieinstal.exe`
  in Arabic, British English and American English. These are the reference
  for the original interface wording.
* `SIGNUP/install.ins` — branding metadata (`CompanyName=Microsoft
  Corporation`, `IE 11.0.22621.1`).

The original toolbar, tab strip, address bar, favourites bar, menu and status
bar resources themselves live in `ieframe.dll`, which is a Windows component
and is **not** in this archive.

## Windows specific components

| Component | Where it comes from | Used by IE Reborn |
|---|---|---|
| `ieframe.dll` | Windows component store | Kept — it provides the original frame. |
| `mshtml.dll` (Trident) | Windows component store | Kept but hidden under the Chromium content. |
| `urlmon.dll` | Windows component store | Replaced by Chromium's URL parser. |
| `wininet.dll` | Windows component store | Replaced by the Chromium network stack. |
| `iertutil.dll` | Windows component store | Used by the original bootstrap. |
| `iertutil.dll` ordinals | Windows component store | The engine resolution path. |

## What can safely be modified

* **Nothing in `Original/`.** The directory is the recovery reference and is
  never written to by a build script.
* `iexplore.exe`, `ieframe.dll`, `mshtml.dll`, `IEShims.dll` and
  `hmmapi.dll` are signed or protected Windows components. Modifying them
  breaks the Authenticode signature, breaks Windows Component Based
  Servicing and breaks Windows Update. This project does not touch them.
* The `.mui` files and `install.ins` are data and could be read, but changing
  them would not add a rendering engine.
* `Original/ie11.zip` is read-only evidence of what was downloaded and is
  checksum-verified on every CI run.

## Redistribution

**The archive contains Microsoft binaries.** Microsoft does not grant
redistribution rights for Internet Explorer binaries. The repository is
currently public, so the archive is publicly downloadable.

This is a real compliance problem and it is the user's decision, not
something to change silently. The options are:

1. **Make the repository private** (recommended) and keep the archive as the
   internal reference it is meant to be.
2. **Stop tracking the archive** and keep it outside git. The archive is
   reproducible from the FileGarden link, so `Original/ie11.zip` can be
   removed from the index with
   `git rm --cached Original/ie11.zip` while the local copy stays.
3. Obtain explicit permission from Microsoft before publishing it.

`Original/ie11.zip` was already tracked by the repository before this work
started and has been left tracked, because the brief requires the archive to
be preserved and maintained, and because removing it from the index would
not remove it from the history anyway.

**This needs a decision from the repository owner.** The concrete options
are listed above; making the repository private is the simplest one and
does not require any history rewrite.

## The inspection tool

`Development/scripts/inspect-pe.py` is the read-only PE parser used for
this analysis:

```bash
python3 Development/scripts/inspect-pe.py Original/ie11
python3 Development/scripts/inspect-pe.py Original/ie11 --json
```

It uses only the Python standard library, never writes to its input and
works on any platform.
