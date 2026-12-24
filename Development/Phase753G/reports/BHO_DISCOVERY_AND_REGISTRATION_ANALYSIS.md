# BHO Discovery and Registration Analysis (Phase 7.5.3G)

## Separate mechanisms
1. **COM class registration** (required for CoCreateInstance): CLSID key + InprocServer32 path + ThreadingModel=Apartment under HKCU\Software\Classes\CLSID (per-user) or HKLM equivalent.
2. **IE BHO discovery** (required for IE to load BHO): Browser Helper Objects key containing CLSID. Commonly documented under HKLM\...\Browser Helper Objects; HKCU equivalent is proposed for per-user test.
3. **DLL loading**: COM resolves InprocServer32 and loads DLL (bitness must match process).
4. **BHO activation**: IE calls CoCreateInstance/QueryInterface for IObjectWithSite and calls SetSite.
5. **Event delivery**: BHO queries connection point container, finds DIID_DWebBrowserEvents2, Advises sink.

## Proposed HKCU locations (disposable runner experiment only)
- COM: `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}\InprocServer32`
- BHO discovery: `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`

## What is NOT assumed
- HKCU BHO discovery is not assumed to work on Server 2022; must be tested empirically.
- CoCreateInstance success does not prove IE BHO discovery.

## HKLM
- Not to be modified. Read-only observation only.
