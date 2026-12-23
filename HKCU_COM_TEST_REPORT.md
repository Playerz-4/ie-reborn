# HKCU COM Test Report (Phase 7.3C)

**Status:** NOT EXECUTED (no registry writes performed).

## Policy
- HKCU only. No HKLM. No admin. No machine-wide install. No Protected Mode bypass. No security weakening.

## Read-only observations
- HKCU BHO key exists: `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects` (contains at least `{49255D8D-9D2A-4BFB-868F-4A26EA97D73E}`).
- HKLM BHO keys also exist (observed, not modified).
- WOW6432Node HKCU/HKLM BHO keys exist.
- ShellWindows COM access to genuine IE windows works (read-only).

## Planned reversible tests (not run)
1. Register temporary test CLSID under HKCU\Software\Classes only; verify; remove.
2. Register ReB0rn BHO CLSID under HKCU (and WOW6432Node if needed for 32-bit IE); observe IE load; remove.
3. Register ReB0rn DocObject CLSID/MIME under HKCU only; test activation; remove.
4. Confirm no HKLM writes and cleanup complete.

## Why not run
- No built registerable COM DLL/server artifact for Phase 7.3C.
- No explicit per-test authorization to write HKCU keys in this session.
- Risk must be minimized on shared school-managed machine.

## Result
**BLOCKED/UNVERIFIED.** Read-only feasibility only; no HKCU writes.