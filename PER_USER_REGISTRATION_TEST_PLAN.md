# Per-User Registration Test Plan (Phase 7.3 / HKCU Only)

**Status:** PLAN ONLY. **No registration/install performed.**  
**Hard rules:** HKCU/user-scope only. No HKLM. No admin. No machine-wide install. No Protected Mode bypass. No security weakening.

## Preconditions
- Supported machine with genuine Internet Explorer (not just Edge IE mode) for BHO/DocObject integration tests.
- Test binaries built from `Development/Phase73` (or later milestone) with matching bitness.
- User-writable install path: `%LOCALAPPDATA%\IE-Reborn\`.
- Rollback script/commands prepared before any test.
- Explicit per-test authorization before writing any HKCU key.

## 1. HKCU COM class registration (safe baseline)
**Goal:** confirm COM object can be registered per-user only.
- Register test CLSID under `HKCU\Software\Classes\CLSID\{...}` (InProcServer32 = `%LOCALAPPDATA%\IE-Reborn\...dll`, ThreadingModel=Apartment).
- For 32-bit on 64-bit OS, test `HKCU\Software\Classes\Wow6432Node\CLSID\{...}` as appropriate.
- Verify with `reg query` / PowerShell (HKCU only).
- Unregister/delete only those HKCU keys.

**Pass criteria:** object resolves from HKCU without HKLM/admin.  
**Requires genuine IE:** No (COM plumbing only), but IE test later does.

## 2. HKCU BHO registration / IE load test
**Goal:** determine if genuine IE loads per-user BHO.
- Register ReB0rn BHO CLSID in HKCU Classes.
- Add BHO entry under `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}` (name/value per policy; no HKLM).
- Launch genuine IE (32-bit and 64-bit as applicable) and observe BHO log (`%LOCALAPPDATA%\IE-Reborn\Logs\`).
- Confirm `SetSite`/`BeforeNavigate2` events received.

**Pass criteria:** IE loads BHO and BeforeNavigate2 fires.  
**Blocker if fails:** HKCU BHO not honored by IE -> report exact limitation; do not switch to HKLM/admin.  
**Requires genuine IE:** Yes.

## 3. HKCU ActiveX DocObject registration
**Goal:** test per-user DocObject activation.
- Register DocObject CLSID/ProgID under HKCU Classes.
- Add DocObject category/MIME association under HKCU Classes only (exact keys per implementation).
- Test local HTML page that invokes DocObject via object tag/MIME navigation in genuine IE.
- Verify in-place activation, resize, close.

**Pass criteria:** DocObject activates inside IE content area with no HKLM/admin.  
**Requires genuine IE:** Yes.

## 4. Per-user MIME filter registration
**Goal:** determine if MIME filter/doc routing can be per-user.
- Register MIME handler under HKCU Classes MIME database keys only.
- Test HTTP/HTTPS navigation interception/activation.
- If IE ignores HKCU MIME filter, record exact OS/IE behavior.

**Pass criteria:** supported MIME navigations route to ReB0rn DocObject.  
**Blocker if fails:** document limitation; do not use HKLM.  
**Requires genuine IE:** Yes.

## 5. x86/x64 compatibility
- Build/register x86 and x64 binaries separately (matching IE host bitness).
- Test x86 IE and x64 IE (where present).
- Confirm correct CLSID/InProcServer32 path and WOW6432Node handling.

**Requires genuine IE:** Yes.

## 6. Protected Mode compatibility
- Test with IE Protected Mode on (default) and record behavior.
- Do not disable Protected Mode; do not bypass UAC/UIPI.
- If per-user registration/activation fails only in Protected Mode, document as blocker.

**Requires genuine IE:** Yes.

## 7. Uninstallation / cleanup
- Remove only HKCU keys created by test.
- Remove `%LOCALAPPDATA%\IE-Reborn\` test files/logs if authorized.
- Verify no HKLM keys created, no services/tasks/drivers installed.
- Confirm IE starts normally after cleanup.

## Evidence to capture
- OS build, IE version/bitness.
- Exact registry keys created/removed (HKCU paths only).
- Logs/screenshots.
- PASS/FAIL/BLOCKED per test. No silent fallback to admin/HKLM.