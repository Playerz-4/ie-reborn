# COM DLL Packaging Report (Phase 7.3C.1)

## Built artifacts (CI-verified)
Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51295073207 (PASS)

- x64 `RebornBHO.dll` (70144 B) SHA256 `83FD4C4D8DF9DB084CC675D2A67C63575E290E71F3EECA600E36CC62262528A3`
- x64 `RebornDocObject.dll` (25088 B) SHA256 `E984A9EEFD43E72B0CAC3B332C151E0488FBF029274744BF489CDC3EFA0481B1`
- x86 `RebornBHO.dll` (61440 B) SHA256 `A5225193FCE839DEF2C4DB6102D2FD98AF529BB7434A7A7B698C44592219CBA8`
- x86 `RebornDocObject.dll` (20480 B) SHA256 `5F86815D682F8EAF59179A58EC7B7564EB4EBBCF903F1465CF23E632FD7F145D`

## Packaging details
- Shared DLLs (not static libs) with `.def` exports.
- Exports: `DllCanUnloadNow`, `DllGetClassObject`, `DllRegisterServer`, `DllUnregisterServer`.
- BHO and DocObject have separate CLSIDs and separate DLLs.
- No automatic registration during build/install.

## Not proven
- Runtime registration/activation in genuine IE.