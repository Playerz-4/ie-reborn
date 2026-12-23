# IE Environment Verification (Phase 7.5.1)

**Date:** 2026-12-23
**Method:** Read-only local inspection (no registry writes, no IE launch)

## File presence

| Check | Result | Evidence |
|---|---|---|
| `iexplore.exe` (x64) | Present | `C:\Program Files\Internet Explorer\iexplore.exe` (846280 bytes) |
| `iexplore.exe` (x86) | Present | `C:\Program Files (x86)\Internet Explorer\iexplore.exe` (821176 bytes) |
| `ieframe.dll` (x64) | Present | `C:\WINDOWS\System32\ieframe.dll` (7458816 bytes) |
| `ieframe.dll` (x86) | Present | `C:\WINDOWS\SysWOW64\ieframe.dll` (6281216 bytes) |

## COM/registry presence (read-only)

| Check | Result | Evidence |
|---|---|---|
| CLSID `{0002DF01-0000-0000-C000-000000000046}` (Internet Explorer) | Exists | HKCR CLSID present |
| CLSID `{9BA05972-F6A8-11CF-A442-00A0C90A8F39}` (ShellWindows) | Exists | HKCR CLSID present |
| CLSID `{EAB22AC0-30C1-11CF-A7EB-0000C05BAE0B}` (checked) | Missing | Not found by this lookup |
| HKCU BHO key | Exists | contains `{49255D8D-9D2A-4BFB-868F-4A26EA97D73E}` |
| HKLM BHO key | Exists | contains expected enterprise/vendor entries |
| HKLM WOW6432Node BHO key | Exists | contains expected enterprise/vendor entries |
| ReB0rn BHO CLSID registered | Missing | `HKCR\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` not present (expected) |

## Verification levels

1. IE files present: **YES**
2. IE COM components/keys present: **PARTIAL/YES (by registry presence)**
3. IE activation succeeding: **NOT VERIFIED** (not attempted; would require safe/authorized runtime test)
4. BHO loaded by IE: **NO / NOT VERIFIED**
5. Live navigation event received: **NO / NOT VERIFIED**
