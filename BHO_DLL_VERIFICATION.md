# BHO DLL Verification (Phase 7.3C.3)

## Artifacts (CI run 51295073207, PASS)
| Arch | File | Size | SHA256 | Machine | Exports |
|---|---|---:|---|---|---|
| x64 | RebornBHO.dll | 70144 | 83FD4C4D8DF9DB084CC675D2A67C63575E290E71F3EECA600E36CC62262528A3 | 8664 | DllCanUnloadNow/GetClassObject/RegisterServer/UnregisterServer |
| x86 | RebornBHO.dll | 61440 | A5225193FCE839DEF2C4DB6102D2FD98AF529BB7434A7A7B698C44592219CBA8 | 14C | DllCanUnloadNow/GetClassObject/RegisterServer/UnregisterServer |

## Local copy (prepared, no registration)
- `%LOCALAPPDATA%\IE-Reborn\bin\x64\RebornBHO.dll` (hash matches)
- `%LOCALAPPDATA%\IE-Reborn\bin\x86\RebornBHO.dll` (hash matches)

## Code/behavior inspection
- CLSID: `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (`src/common/Guids.h`)
- Class factory: `SimpleClassFactory<RebornBHO>` in `DllGetClassObject` (CLSID checked).
- `IObjectWithSite`/`IDispatch`/DWebBrowserEvents2 implemented in `src/bho/RebornBHO.*`.
- Refcount/lifetime: Interlocked AddRef/Release; module lock on ctor/dtor/factory.
- Registration code HKCU-only (no HKLM).

## IE process architecture (observed)
- `iexplore.exe` pid 15340: `C:\Program Files\Internet Explorer\iexplore.exe` (64-bit path)
- Tab/content processes (9364/10624/15144/16156/18528): `C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE` (32-bit path)
**Implication:** BHO may need to be registered for the bitness that actually hosts the BHO (commonly 32-bit tab process on this setup). Registry view/WOW6432Node must match. This requires careful per-arch registration test.