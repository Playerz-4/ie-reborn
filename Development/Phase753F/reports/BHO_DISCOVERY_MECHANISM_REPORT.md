# BHO Discovery Mechanism Report (Phase 7.5.3F)

## Observed
- HKLM BHO keys exist on windows-2022 and contain existing BHOs (SSO/IEToEdge-related CLSIDs), confirming normal BHO discovery locations are present.
- HKCU BHO key did not exist on runner by default.

## Known/expected mechanism (from prior phases + code)
- IE discovers BHOs from `Browser Helper Objects` registry keys (HKLM and/or HKCU depending on policy/support) and instantiates COM objects by CLSID.
- COM class registration (CLSID/InprocServer32/ThreadingModel) is separate from BHO discovery entry.

## Not proven
- That HKCU-only BHO discovery is sufficient on this Server 2022 image for IE to load our BHO.
- That per-user registration will be allowed by runner policy/Defender.

## Safety
- No HKCU/HKLM writes performed. No policy bypass.
