# Phase 7.5.3D Execution-First Test Ledger

| Test | Attempted? | Actual Result | Evidence | Remaining Issue |
|---|---|---|---|---|
| Genuine IE launch | YES | PARTIAL | `iexplore.exe` exists x86+x64 (11.00.26100.9168). `Start-Process "...\iexplore.exe" about:blank` -> process not running after 3s (likely Edge handoff on Win11); `Start-Process ... -Embedding` -> PID 27228 observed running, then terminated by test cleanup. | Full IE UI navigation not exercised; BHO not registered so no BHO load possible. |
| BHO COM activation | YES | FAIL (expected, no registration) | PowerShell CoCreateInstance(CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`, IUnknown, CLSCTX_INPROC_SERVER) returned `HRESULT=0x80040154 (REGDB_E_CLASSNOTREG)`. Read-only registry confirms CLSID absent under HKCU/HKLM/HKLM WOW6432Node Classes\CLSID. | Requires authorized HKCU per-user COM+BHO registration (registry write) for matching-bitness DLL. |
| SetSite | NO (blocked) | NOT TESTED | Cannot execute in genuine IE without registered/loaded BHO. Unit/CI evidence exists for mocked COM only. | Needs authorized HKCU registration + IE process loading BHO. |
| DWebBrowserEvents2 | NO (blocked) | NOT TESTED | Same blocker as SetSite. | Needs genuine IE BHO activation. |
| BeforeNavigate2 | NO (blocked) | NOT TESTED | Same blocker. | Needs genuine IE BHO activation. |
| Authenticated IPC | YES (CI) / local blocked | PASS (CI controlled client) / BLOCKED (local exe) | CI Phase75C run 51602007584 SUCCESS x86+x64: real CEF init + real browser creation + authenticated named-pipe IPC nav request accepted + shutdown (sandbox ON, controlled client). Local artifact `Phase75CNavigationBridgeTests.exe` download attempted; execution blocked: `Access is denied` (Windows security control). No repeated execution. | Local runtime execution blocked by environment security policy; genuine IE-originated IPC not tested. |
| CEF navigation | YES (CI smoke) | PASS (controlled smoke) | CI 51602007584 smoke passed on x86+x64. Not a visual rendering proof. | Visible rendering and genuine IE origin not proven. |
| Visible rendering | NO (no authorized local runtime) | NOT TESTED | No screenshot/visual evidence; CI smoke does not capture pixels. | Needs runnable host + capture mechanism in authorized environment. |
| Shutdown and cleanup | YES (CI smoke) | PASS (CI smoke scope) | CI 51602007584 completed cleanly. | Genuine IE process cleanup not tested. |

## External blockers (evidence)
- ReB0rn BHO CLSID not registered (read-only registry check). CoCreateInstance actual result: `0x80040154 REGDB_E_CLASSNOTREG`.
- Local execution of downloaded CI binaries blocked (`Access is denied`) - environment security control; not bypassed, not repeated.
- Prior project evidence (Phase 7.5.1/7.5.3B): Defender ASR Event 1121 rule `01443614-CD74-433A-B99E-2ECDC07BFC25` blocked related test executable; no bypass.

## Exact HKCU-only registration changes (NOT performed; authorization required)
Per-user, matching-bitness only (no HKLM). Example for x64 DLL:

- `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` = `IE Reborn BHO (Phase 7.5)`
- `HKCU\Software\Classes\CLSID\{...}\InprocServer32` = `<absolute path to Phase75BhoSkeleton.dll>`
- `HKCU\Software\Classes\CLSID\{...}\InprocServer32\ThreadingModel` = `Apartment`
- `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` = `IE Reborn BHO`

For x86 IE on 64-bit Windows, also needs matching WOW6432Node per-user class registration as applicable:
- `HKCU\Software\Classes\Wow6432Node\CLSID\{...}\InprocServer32` (and same BHO key under HKCU\...\Explorer\Browser Helper Objects).

## Rollback (prepared)
- Delete `HKCU\Software\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (and Wow6432Node variant if created).
- Delete `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`.
- Restart IE processes.

## Authorization needed to proceed with genuine IE activation
Explicit user/admin authorization to perform the HKCU-only registry writes above for a specified DLL path/bitness, plus acceptance/handling of possible Defender ASR block by authorized admin/user (no bypass). Without that, genuine IE BHO load/SetSite/BeforeNavigate2 cannot be executed.
