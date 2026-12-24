# BHO DLL Artifact Verification (Phase 7.5.3E)

## Source of artifacts (actual)
- GitHub Actions Phase75 run 51602007484 (commit `baec7ed`), downloaded read-only via `gh run download`.

## x64 (`phase75-x64` / Phase75BhoSkeleton.dll)
- Size: 57856 bytes
- PE machine: 0x8664 (x64)
- Exports found by binary inspection: `DllGetClassObject`, `DllCanUnloadNow`, `DllMain`
- Missing: `DllRegisterServer`, `DllUnregisterServer`, `DllInstall`
- Import strings observed: KERNEL32.dll, OLEAUT32.dll, bcrypt.dll, VCRUNTIME140.dll, MSVCP140.dll (partial string scan)

## x86 (`phase75-x86` / Phase75BhoSkeleton.dll)
- PE machine: 0x014C (x86)
- Exports found: `DllGetClassObject`, `DllCanUnloadNow`, `DllMain`
- Missing: `DllRegisterServer`, `DllUnregisterServer`

## Conclusion
- Built artifacts match the current Phase75 BHO target/CLSID implementation.
- DLLs are not self-registering; manual HKCU registration would be required (authorization-gated).
- No local execution of DLL/EXE artifacts performed beyond not-possible/blocked cases; inspection only.
