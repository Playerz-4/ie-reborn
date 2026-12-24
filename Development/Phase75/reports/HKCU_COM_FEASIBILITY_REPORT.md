# HKCU COM Feasibility Report (Phase 7.5.3B)

## Question
Can HKCU per-user COM registration provide an admin-free path for ReB0rn BHO/DocObject activation in genuine IE?

## Findings
- **Admin elevation:** Not required for HKCU writes by standard user.
- **Registry modifications:** Required (`HKCU\Software\Classes\CLSID\...`, and for BHO `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{CLSID}`; x86 on x64 may require WOW6432Node view considerations).
- **IE support (BHO):** Technically plausible and historically supported per-user path; requires correct bitness DLL (x86 IE uses x86 DLL, x64 IE uses x64 DLL) and correct COM/BHO keys.
- **IE support (DocObject):** Technically possible in principle via COM registration but more complex (DocObject/ActiveDoc server, MIME/file association/protocol handling); higher integration risk.
- **Machine policy risk:** School/enterprise policy may disable BHOs or block COM extensions; Defender ASR previously blocked `Phase73RegTest.exe` (rule `01443614-CD74-433A-B99E-2ECDC07BFC25`), showing execution/registration-adjacent workflows can be blocked.
- **This phase constraint:** "No registry modifications during this phase" and "Do not attempt HKCU registration without separate explicit authorization" => **NOT ATTEMPTED**.

## Result
- HKCU COM registration: **FEASIBLE IN PRINCIPLE / BLOCKED FOR THIS PHASE** (admin-free but registry-writing; requires explicit authorization + policy/ASR acceptance).

## Required for a future authorized test
- Explicit authorization for HKCU-only writes.
- Rollback script (delete only created keys).
- ASR/policy allow/exception decision by administrator (not bypassed by code).
- x86 and x64 IE runtime verification.
