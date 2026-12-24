# Phase 7.5.3D Execution-First Test Ledger (updated)

| Test | Attempted? | Actual Result | Evidence | Remaining Issue |
|---|---|---|---|---|
| Genuine IE launch (x64) | YES | **PARTIAL** | `C:\Program Files\Internet Explorer\iexplore.exe` exists (11.00.26100.9168). `Start-Process iexplore.exe about:blank` -> no process after 3s (likely Win11 Edge handoff). `Start-Process iexplore.exe -Embedding` -> PID 27228 observed running, then terminated by cleanup. | IE binary launches; BHO not registered so no BHO load. |
| Genuine IE launch (x86) | YES | **PARTIAL/INCONCLUSIVE** | `C:\Program Files (x86)\Internet Explorer\iexplore.exe` exists (11.00.26100.9168). `Start-Process ... -Embedding` -> process not observed after 2s. | May be handoff/bitness/session behavior; not evidence of IE missing. |
| BHO COM activation (unregistered) | YES | **FAIL (expected)** | PowerShell/ole32 `CoCreateInstance(CLSID {D7A4B8C1-6D31-4F2A-9E55-100000000001}, IUnknown, CLSCTX_INPROC_SERVER)` returned `HRESULT=0x80040154 (REGDB_E_CLASSNOTREG)`. | Requires authorized HKCU per-user COM+BHO registration. |
| Registry inspection (read-only) | YES | **PASS (evidence collected)** | ReB0rn CLSID absent in HKCU/HKLM/HKLM WOW6432Node Classes\CLSID. BHO keys exist; existing BHOs listed (no ReB0rn). No writes performed. | Registration absent (blocker). |
| BHO DLL artifact inspection (x64) | YES | **PASS** | CI artifact `Phase75BhoSkeleton.dll` (x64, machine 0x8664, 57856 bytes) from run 51602007484: exports `DllGetClassObject`, `DllCanUnloadNow`, `DllMain`; no `DllRegisterServer`. | Built DLL exists; not registered/loaded in IE. |
| BHO DLL artifact inspection (x86) | YES | **PASS** | CI artifact `Phase75BhoSkeleton.dll` (x86, machine 0x014C) from run 51602007484: exports `DllGetClassObject`, `DllCanUnloadNow`, `DllMain`; no `DllRegisterServer`. | Same. |
| DPAPI bootstrap round-trip (in-process) | YES | **PASS** | PowerShell/.NET `ProtectedData.Protect/Unprotect(CurrentUser)` round-trip for bootstrap payload returned `DPAPI_ROUNDTRIP_OK=True` (blob 246 bytes). | Confirms DPAPI mechanism available on this machine. |
| Local CI test exe execution | YES (once) | **BLOCKED by policy** | Downloaded `Phase75CNavigationBridgeTests.exe` and `Phase75BhoTests.exe` executed once each -> `Access is denied` (Windows security control). No repeated attempts. | Local execution of downloaded binaries blocked; CI is execution environment. |
| Phase75 unit/IPC tests | YES (CI) | **PASS** | https://github.com/Playerz-4/ie-reborn/actions/runs/51602007484 SUCCESS (x86+x64). | Not genuine IE runtime. |
| Phase75C real CEF host + authenticated IPC smoke | YES (CI) | **PASS (controlled client)** | https://github.com/Playerz-4/ie-reborn/actions/runs/51602007584 SUCCESS (x86+x64): real CEF init, real browser creation, authenticated named-pipe IPC nav request accepted, clean shutdown, sandbox ON. Controlled local test client, NOT genuine IE. | Genuine IE-originated IPC not tested. |
| SetSite in genuine IE | NO (blocked) | **NOT TESTED** | BHO not registered/loaded in IE. | Needs authorized HKCU registration. |
| DWebBrowserEvents2 in genuine IE | NO (blocked) | **NOT TESTED** | Same blocker. | Same. |
| BeforeNavigate2 in genuine IE | NO (blocked) | **NOT TESTED** | Same blocker. | Same. |
| Genuine IE -> IPC -> CEF navigation | NO (blocked) | **NOT TESTED** | Genuine IE BHO activation blocked. | Same. |
| Visible webpage rendering from IE path | NO (blocked) | **NOT TESTED** | No genuine IE path; no pixel capture. | Same + visual capture. |
| Shutdown/cleanup (genuine IE) | NO (blocked) | **NOT TESTED** | No genuine IE BHO session. | Same. |

## External blockers (actual evidence)
- `CoCreateInstance` for ReB0rn CLSID: `0x80040154 REGDB_E_CLASSNOTREG` (actual). CLSID absent in registry (read-only check).
- Downloaded CI EXEs blocked locally: `Access is denied` (actual, once each; no repeats).
- Prior known ASR Event 1121 rule `01443614-CD74-433A-B99E-2ECDC07BFC25` blocked related test EXE (Phase 7.5.1 evidence); no bypass.

## Authorized next action required (not performed)
HKCU-only per-user registration (registry write) for matching-bitness DLL, explicit authorization required:

- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` = `IE Reborn BHO (Phase 7.5)`
- `HKCU\Software\Classes\CLSID\{...}\InprocServer32` = `<absolute path to Phase75BhoSkeleton.dll>`
- `HKCU\Software\Classes\CLSID\{...}\InprocServer32\ThreadingModel` = `Apartment`
- `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` = `IE Reborn BHO`
- x86-on-x64 case: matching `HKCU\Software\Classes\Wow6432Node\CLSID\{...}` InprocServer32 as needed.

Rollback: delete those HKCU keys (and Wow6432Node variant), restart IE. No HKLM. No bypass.
