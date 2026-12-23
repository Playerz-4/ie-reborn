# Genuine IE Availability Report (Phase 7.3C)

**Date:** 2026-12-23  
**Environment:** Windows 11 Enterprise 10.0.26200 (x64), user context (no admin)

## Evidence (read-only)

### Binaries present
- `C:\Program Files\Internet Explorer\iexplore.exe` — present, version 11.00.26100.9168
- `C:\Program Files (x86)\Internet Explorer\iexplore.exe` — present

### Runtime observation
- Existing genuine IE windows were present during assessment:
  - `IEFrame hwnd=789234 pid=15340` title "Order Pizza: Delivery Or Takeaway | Papa Johns United Arab Emirates - Internet Explorer" (visible)
  - `IEFrame hwnd=8128876 pid=15340` title "youtube.com - Search Images - Internet Explorer" (visible)
- ShellWindows COM enumeration succeeded (read-only) and returned Internet Explorer IWebBrowser2-accessible windows with real URLs (Bing/Wikipedia/example.com/Papa Johns) for HWND 789234 / 8128876.
- A new launch test: `Start-Process iexplore.exe about:blank` resulted in Edge opening (`msedge` window "about:blank - School - Microsoft? Edge"); no new IEFrame was found for that launch.

## Assessment
- **Classic IE COM/IEFrame hosting:** AVAILABLE/OBSERVED on this machine (real IEFrame windows + ShellWindows COM access worked).
- **Launching new classic IE instances via iexplore.exe:** INCONSISTENT/REDIRECTED TO EDGE in tested case (Edge IE-mode/redirect behavior observed).
- **Edge IE mode substitution:** NOT used as proof of classic IE compatibility.

## Blockers / caveats
- Environment is not a clean controlled genuine-IE test lab; existing IE windows were already running (from prior companion session).
- New-instance launch behavior may be policy-controlled (Edge redirect observed).
- Protected Mode/BHO/DocObject activation not proven by this assessment.
- No HKCU/HKLM registration changes were made.

## Conclusion
Genuine IE COM interfaces are available on this machine (observed). Runtime activation tests for ReB0rn BHO/DocObject remain possible in principle but were **not executed** in this phase (no built/registerable COM DLL package and no explicit per-test HKCU registration authorization). Edge redirect for new iexplore launches is a caveat to document.