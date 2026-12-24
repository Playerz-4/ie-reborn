# Genuine IE BHO Activation Report (Phase 7.5.3I.1)

## Status
NOT TESTED (no registry-write/runtime experiment authorized).

## Planned test (after explicit authorization only)
1. Verify x64 ATL BHO DLL SHA256 + PE machine + exports.
2. Record original relevant HKCU state.
3. Apply only authorized temporary HKCU registration.
4. Verify created registry values.
5. Launch genuine x64 Internet Explorer 11 (COM InternetExplorer.Application, controlled navigation to about:blank then https://example.com).
6. Identify IE processes and inspect loaded modules for Phase75AtlIeIntegration.dll.
7. Capture BHO log %TEMP%\ie_reborn_bho_atl.log for SetSite/ConnectSink/BeforeNavigate2 events.
8. Report PASS/FAIL/BLOCKED/NOT TESTED per check.

## Pass criteria
- PASS for activation requires genuine IE11 x64 loads the BHO DLL and invokes SetSite (evidence).
- BeforeNavigate2 reaching BHO is separate required milestone for navigation-event integration.

## Non-evidence
- COM activation alone != IE BHO loading.
- DLL on disk != activation.
- IE launch != integration.
