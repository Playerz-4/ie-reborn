# COM Class Factory Report (Phase 7.3C.1)

## Implementation
- `src/common/ClassFactory.h`: `SimpleClassFactory<T>` implements `IClassFactory` (CreateInstance/LockServer) with refcount and module lock integration.
- `DllGetClassObject` (BHO/DocObject servers) validates CLSID and returns class factory.
- `DllCanUnloadNow` returns `S_OK` only when module lock count is zero.
- Objects increment/decrement module lock on ctor/dtor (`ComModule`).

## Verification
- Compiled into both DLLs for x86/x64 (CI run 51295073207).
- Export presence verified by dumpbin.

## Not tested
- Actual COM activation by genuine IE / regsvr32 / CoCreateInstance runtime path. (No registration/execution performed.)