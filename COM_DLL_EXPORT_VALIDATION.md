# COM DLL Export Validation (Phase 7.3C.1)

**Source:** GitHub Actions run 51295073207 (windows-latest, MSVC), artifact logs `exports-*.log`.

## x64 (machine 8664)
### RebornBHO.dll
- DllCanUnloadNow
- DllGetClassObject
- DllRegisterServer
- DllUnregisterServer

### RebornDocObject.dll
- DllCanUnloadNow
- DllGetClassObject
- DllRegisterServer
- DllUnregisterServer

## x86 (machine 14C)
### RebornBHO.dll
- DllCanUnloadNow
- DllGetClassObject
- DllRegisterServer
- DllUnregisterServer

### RebornDocObject.dll
- DllCanUnloadNow
- DllGetClassObject
- DllRegisterServer
- DllUnregisterServer

## Result
**PASS** (exports and architecture verified by dumpbin in CI). Runtime activation not verified.