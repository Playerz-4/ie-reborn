# Original IE11 archive inspection

Source: `https://file.garden/adqRcT8ZxlwaPfeT/ie11.zip`
Archive stored unchanged at `../../ie11.zip`. Extracted to `../../Original/ie11/`.

## Inventory

| File | Size | Type / role |
|---|---:|---|
| `iexplore.exe` | 846,280 | Signed Microsoft Internet Explorer executable (11.00.26100.9168). Main browser process/frame host. |
| `ieframe.dll` (not in archive; system copy inspected at `C:\Windows\System32\ieframe.dll`) | 7,458,816 | Browser frame UI/tabs/toolbars/navigation. Protected Windows component. |
| `mshtml.dll` (not in archive; system copy inspected at `C:\Windows\System32\mshtml.dll`) | 24,023,040 | Trident/MSHTML rendering engine. Protected Windows component. |
| `IEShims.dll` | 434,176 | IE compatibility shim DLL. |
| `ieinstal.exe` | 331,776 | IE installer helper. |
| `ielowutil.exe` | 245,760 | Low-integrity utility process. |
| `iediagcmd.exe` | 540,672 | Diagnostics command-line tool. |
| `ExtExport.exe` | 81,920 | Extension export helper. |
| `hmmapi.dll` | 73,728 | HTML help-related API DLL. |
| `images/bing.ico` | 5,430 | Bing icon resource. |
| `SIGNUP/install.ins` | 452 | Branding/setup metadata (`CompanyName=Microsoft Corporation`, IE 11.0.22621.1). |
| `ar-SA`, `en-GB`, `en-US` `*.mui` | small | Localized string resources for executables/DLLs. |

## Identification method

- PE header check: all executables/DLLs begin with `MZ`.
- Authenticode verification: `iexplore.exe` signature is **Valid**, signed by
  `CN=Microsoft Windows, O=Microsoft Corporation`.
- File version info: `iexplore.exe` reports `Internet Explorer`, `11.00.26100.9168`.
- Interface resources: MUI files contain localized UI strings; `ieframe.dll` (system
  copy) contains toolbars/tabs/dialog resources; `bing.ico` is a UI icon resource.

## Safe modification assessment

- `Original/` is untouched and is the recovery reference.
- `iexplore.exe`, `ieframe.dll`, `mshtml.dll`, `IEShims.dll` are signed/protected
  Windows binaries. Modifying them breaks signature/security and is not used here.
- MUI files and `install.ins` are data/resources and could be studied, but changing
  them does not add a new rendering engine.
- The development shell uses the extracted `iexplore.exe` icon as a visual reference
  asset and otherwise keeps original binaries read-only.

## Development copy

`Development/` contains source, build scripts, and UI assets. No file in
`Original/` is overwritten by any build script.
