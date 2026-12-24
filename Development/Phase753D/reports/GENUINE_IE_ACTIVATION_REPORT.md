# Genuine IE Activation Report (Phase 7.5.3D)

## Read-only findings
- IE present: `C:\Program Files\Internet Explorer\iexplore.exe` and `C:\Program Files (x86)\Internet Explorer\iexplore.exe` (from Phase 7.5.3B evidence).
- Existing BHO registry keys present (read-only): HKCU/HKLM/ WOW6432Node Browser Helper Objects keys exist. ReB0rn CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` **not registered**.
- No HKCU/HKLM registry writes performed in this phase.

## Legitimate activation requirements (current BHO)
- In-proc COM DLL registration for CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` with matching bitness.
- BHO registration under `Browser Helper Objects` for the same CLSID (HKCU per-user possible in principle; HKLM machine-wide prohibited by constraints).
- DLL must be loadable by IE (bitness match: x64 IE loads x64 BHO; x86 IE loads x86 BHO).
- Windows/Defender/ASR policies must allow DLL load/behavior (Phase 7.5.1 observed ASR Event 1121 block for related test workflow; no bypass attempted).

## Authorization / policy gate
- HKCU registration is **registry-writing** and requires explicit authorization. **No authorization obtained. No registration attempted.**
- HKLM/machine-wide registration prohibited.
- No DLL injection, no manifest patching, no policy bypass.

## Result
- Genuine IE BHO activation: **BLOCKED** (no authorized registration path executed; no supported admin-free no-registry-write IE BHO discovery method).
- Runtime evidence of IE loading BHO: **NOT TESTED/BLOCKED**.
