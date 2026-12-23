# Per-User Installation Report (Phase 7.3 Jade-Style, Audit)

**Status:** Audit only. No registration/install performed.  
**Policy (owner-approved):** PER-USER ONLY. No HKLM. No admin. No machine-wide config.

## Target layout
- Binaries: `%LOCALAPPDATA%\IE-Reborn\` (x86/x64 as needed)
- Profiles/settings/extensions/themes: `%LOCALAPPDATA%\IE-Reborn\Profiles\<profile>\` (or user AppData)
- Logs/cache: `%LOCALAPPDATA%\IE-Reborn\Logs\` / `%LOCALAPPDATA%\IE-Reborn\Cache\`

## Per-user registration feasibility (needs real Windows/IE test)

| Component | Preferred per-user location | Feasible without admin? | Risk/notes |
|---|---|---:|---|
| COM class (CLSID/InProcServer32/ProgID) | `HKCU\Software\Classes\CLSID\...` | Usually yes (user-writable) | Must match bitness; WOW6432Node for 32-bit on 64-bit OS. |
| BHO registration | `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}` | **Unverified / risky** | IE BHO loading is historically documented under HKLM; HKCU behavior varies by IE/Windows version/policy. Must test. |
| ActiveX DocObject category/MIME/docobject | `HKCU\Software\Classes\MIME\Database\Content Type\...`, `HKCU\Software\Classes\CLSID\...\DocObject`, etc. | Maybe for COM objects | IE/URLMon may still consult system settings/policies; Protected Mode/LCIE can complicate. |
| MIME filter / Pluggable Protocol | COM/registry under Classes | Unverified | Requires exact IE/URLMon integration; per-user may be insufficient. |
| IE add-on PreApproved / policy | Policy locations often HKLM/Group Policy | No (if policy-controlled) | School/enterprise GPO can block regardless. |
| Protected Mode low-integrity launch | Jade docs mention PM entries | **Likely no** (system/policy sensitive) | Must not use HKLM/admin workaround. |

## Hard constraints to keep
- No HKLM writes.
- No elevation/UAC admin prompt.
- No machine-wide services/drivers/system file changes.
- No Protected Mode bypass.

## Blockers (current)
- Per-user BHO load by genuine IE: **UNVERIFIED** (must be tested on target Windows/IE).
- Per-user ActiveX DocObject activation inside IE content frame: **UNVERIFIED**.
- Windows 11 has no standalone IE (Edge IE mode) on standard installs: **major compatibility blocker** for “genuine IE”.
- Protected Mode / LCIE / x86-x64 tab process may require behavior not satisfiable per-user.

## Next proof tests (no admin)
1. On a supported Windows with genuine IE, test HKCU-only COM class registration for a harmless test object (user hive only).
2. Test whether IE loads a HKCU-registered BHO (observe via logging; remove after test).
3. Test HKCU DocObject/MIME activation from a local test page.
4. Record exact OS/IE bitness/Protected Mode results.
