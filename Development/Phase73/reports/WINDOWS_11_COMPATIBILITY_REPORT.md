# Windows 11 Compatibility Report (Phase 7.3D.1B)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — distinguishes renderer runtime, IE ActiveX hosting, and genuine IE availability

## 1. Three separate questions (must not be conflated)

| Question | Status |
|---|---|
| 1. Can the renderer run on Windows 11? | **Likely yes** for Chromium/CEF-based approaches; **no (upstream-blocked)** for Jade/Vega as packaged |
| 2. Can a custom renderer be hosted inside genuine IE ActiveX/DocObject surfaces on Windows 11? | **UNRESOLVED / BLOCKED by runtime evidence gaps** (BHO load/ASR/DocObject unproven) |
| 3. Is genuine IE available as a supported Windows 11 browser platform? | **No (not supported).** Residual COM-launchable IE frame observed, but unsupported/retired |

## 2. Evidence

### 2.1 Genuine IE availability on Windows 11 (VERIFIED)
- Microsoft retirement/FAQ/KB 5071357 posture (captured in `Documentation/PHASE6-ARCHITECTURE-DECISION.md`): IE11 desktop app not available on Windows 11; attempts redirect to Edge; supported IE-code scenario is IE Mode in Edge.
- Local observation (prior phases): genuine IE frame can be launched via COM automation and navigated to external HTTPS; 64-bit frame + 32-bit tab processes observed. This is a **residual compatibility surface**, not a supported browser platform.
- Edge IE Mode is **not** acceptable proof for IE Reborn's genuine-IE-frame mission.

### 2.2 Renderer compatibility with Windows 11 (VERIFIED/ESTIMATE)

| Approach | Windows 11 renderer runtime | Evidence |
|---|---|---|
| Official Chromium Content Shell | FEASIBLE/EXPECTED | Chromium Windows build docs: Windows 10+; current toolchain targets Win11 SDK. Not built/tested here (ESTIMATE). |
| Clean-room ReB0rn embedder (Chromium Content API / CEF) | FEASIBLE/EXPECTED | CEF 156 is Windows 10+; local x64 CEF binary present (PE 64-bit). C2 compiled x86/x64 in CI. No Win11 runtime launch in this phase. |
| Jade/Vega | BLOCKED by upstream packaging/support | Jade explicitly blocks Win10/11; installer gate + README. Runtime on Win11 not tested and must not be forced. |

### 2.3 Genuine IE ActiveX hosting on Windows 11 (UNRESOLVED)

| Requirement | Current evidence |
|---|---|
| BHO loads in genuine IE | **NOT PROVEN.** HKCU BHO registration path prepared but not applied (no authorization). Phase 7.3C.3.1: `Phase73RegTest.exe` blocked by IT-managed Defender ASR Event 1121; no `SetSite`/`DWebBrowserEvents2`/`BeforeNavigate2` runtime evidence. |
| DocObject can be instantiated/hosted | **UNRESOLVED.** No runtime probe; no registration; C.3 not complete. |
| MIME filter/URLMon path on Win11 | **UNRESOLVED.** `HKCU\Software\Classes\PROTOCOLS` missing on observed machine; no runtime probe (`Documentation/PHASE6-ARCHITECTURE-DECISION.md` §4.2). |
| Existing IE Protected Mode | IE tab processes observed Low IL in earlier investigation; cross-IL window/IPC constraints apply. No bypass permitted. |
| C2 overlay (non-DocObject) | External companion compiled and launched locally earlier, but **GUI verification incomplete** (manual checklist pending). |

## 3. Per-user / path / process considerations on Windows 11

- `%LOCALAPPDATA%\IE-Reborn` is a normal per-user writable path on Windows 11 (ESTIMATE/standard). Suitable for binaries/profiles/logs if policy allows.
- Per-user renderer processes: feasible for Chromium/CEF/Content Shell when launched by user-owned parent process (ESTIMATE).
- Named pipes can be created per-user with appropriate SDDL/ACL (ESTIMATE; must be implemented and tested).
- HKCU COM registration is per-user but **actual load by IE on this Win11 environment is unproven and currently blocked by ASR policy for the test tool**.

## 4. Security controls (must remain standard)

- Chromium sandbox: must remain enabled.
- Windows Defender/ASR: currently blocks the Phase73 registration test executable (Event 1121). This is an environment/policy constraint; project must not bypass it.
- Protected Mode/Low IL: may affect IPC/windowing; no weakening permitted.
- No HKLM/admin/policy edits.

## 5. Conclusion

Windows 11 can likely run a Chromium/CEF-based renderer process **as a process/runtime**, but this does **not** prove genuine IE ActiveX DocObject embedding works. Genuine IE on Windows 11 is a retired, unsupported compatibility surface with observed COM-launch capability but unresolved/blocked in-process integration (BHO/DocObject). Jade/Vega is additionally blocked by its explicit Win10/11 incompatibility and installer policy conflicts.
