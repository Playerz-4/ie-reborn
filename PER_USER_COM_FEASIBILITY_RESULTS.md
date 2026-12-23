# Per-User COM Feasibility Results (Phase 7.3B)

**Status:** Audit/plan only. **No registration performed on this machine. No HKLM. No admin.**

## Objective
Evaluate whether BHO + ActiveX DocObject can be registered/loaded per-user (HKCU) for genuine IE.

## Findings (evidence-based / constraints)
| Item | Result | Notes |
|---|---|---|
| HKCU COM class registration (`HKCU\Software\Classes\CLSID`) | PLAUSIBLE / UNVERIFIED | User hive writable; common for per-user COM. Must be tested on genuine IE machine. |
| 32/64-bit registry views | REQUIRED / UNVERIFIED | 32-bit IE on 64-bit Windows needs WOW6432Node HKCU Classes; bitness must match host. |
| HKCU BHO registration (`HKCU\...\Explorer\Browser Helper Objects`) | **HIGH RISK / UNVERIFIED** | BHO loading historically documented under HKLM; HKCU acceptance varies by IE/Windows/policy. Real test required. |
| HKCU ActiveX DocObject registration | **UNVERIFIED** | COM object may register per-user, but IE DocObject/MIME activation path may consult additional categories/policy. |
| HKCU MIME filter registration | **UNVERIFIED / RISKY** | MIME/URLMon integration may be system/policy sensitive; must not use HKLM. |
| Protected Mode compatibility | **UNVERIFIED / RISKY** | No bypass allowed. Low-integrity/Protected Mode may block HKCU-only components. |
| Admin elevation required | MUST BE NO | Project constraint; any component requiring admin/HKLM is BLOCKED. |

## Machine observation (this session)
- Windows 11 Enterprise (10.0.26200) present; `iexplore.exe` binary exists (11.00.26100.9168) but genuine-IE integration behavior/IE-mode constraints not fully validated here.
- No HKCU/HKLM registration tests executed.

## Reversible test procedure (authorized genuine-IE environment only)
1. Build x86/x64 DLLs (signed/hashed artifact from CI).
2. Copy to `%LOCALAPPDATA%\IE-Reborn\bin\`.
3. Create only HKCU class/BHO/MIME keys for test CLSID; log exact keys.
4. Launch genuine IE (matching bitness), observe `%LOCALAPPDATA%\IE-Reborn\Logs\`.
5. Verify SetSite/BeforeNavigate2 (BHO) and DocObject activation (object tag/MIME).
6. Remove only created HKCU keys and test files; confirm no HKLM changes.

## Blocker criteria (must report, no workaround)
- If IE does not load HKCU BHO: per-user BHO blocked.
- If DocObject/MIME activation fails without HKLM/policy/admin: per-user DocObject blocked.
- If Protected Mode requires bypass: blocked (bypass forbidden).

## Conclusion
**UNVERIFIED.** Compile foundation exists, but per-user IE load/activation remains the critical blocker to prove on a real genuine-IE test environment.