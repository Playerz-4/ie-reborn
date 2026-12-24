# COM Registration Dry Run (Phase 7.5.3G)

## Status
- Dry-run workflow prepared: `.github/workflows/test-phase753g-bho-registration.yml` (default NO writes).
- Not executed yet in this commit (run after push).

## Expected dry-run checks
- Download x64 Phase75BhoSkeleton.dll from CI run 51602007484.
- Verify PE machine 0x8664 and exports DllGetClassObject/DllCanUnloadNow/DllMain present.
- CoCreateInstance(ReB0rn CLSID) -> expected 0x80040154 before registration.
- Print proposed HKCU keys and rollback commands. No writes.
