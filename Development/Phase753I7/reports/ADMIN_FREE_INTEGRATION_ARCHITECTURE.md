# Phase 7.5.3I.7 Admin-Free Integration Architecture Decision

## Status
**DECISION: NO EVIDENCE OF A SUPPORTED ADMIN-FREE GENUINE-IE BHO DISCOVERY PATH. Alternative admin-free product architecture required if "genuine IE frame + BHO" remains blocked.**

## 1. Goal / constraint
The final IE Reborn product must remain administrator-free and per-user wherever technically possible. It must not require HKLM registration in the final installation. Security controls must not be weakened.

## 2. Options evaluated

### A. Genuine IE11 BHO (current path)
- **How it works (documented):** IE enumerates CLSIDs under `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects` (and WOW6432Node for 32-bit IE) and loads the COM in-proc server implementing `IObjectWithSite`. (MS KB 179230 archive; MS Learn BHO article; AskPerf BHO basics.)
- **Admin-free?** HKLM registration normally requires administrator rights. **Not admin-free** for standard installation.
- **Per-user HKCU?** Not documented by the official BHO discovery refs consulted. Our I.3 HKCU experiment: COM activation succeeded, but genuine IE did not load the BHO. **Unsupported/unproven**.
- **Current result:** HKLM dual-arch also did not load in genuine IE on WS2022 runner (I.6). So even admin-required HKLM path is currently not proven working in that environment.
- **Verdict:** Not a viable admin-free final install path based on available evidence.

### B. Registration-free COM for BHO discovery
- **Theory:** Reg-free COM manifests can activate COM classes without registry writes in some activation scenarios.
- **Problem:** IE BHO discovery is based on enumerating the BHO registry key, not on arbitrary COM activation. Reg-free COM does not create BHO key enumeration. Standalone COM activation was already proven to work (registry case) and still IE did not load BHO.
- **Verdict:** **Unproven and unlikely** for genuine IE BHO discovery. Must not be claimed as solution without genuine IE evidence.

### C. ActiveX DocObject / Browser Band / Toolbar
- Also COM-registered IE extensions; similar registration/discovery constraints. DocObject exists in codebase but is not runtime-proven and would still face registration/discovery/policy constraints.
- **Verdict:** Not admin-free; not proven.

### D. IE Reborn standalone shell/browser host (per-user)
- IE Reborn already has/targets its own host/CEF path in project phases (Chromium/CEF/Blink embedding work in other phase lines). A per-user app can host its own UI and CEF without modifying IE or writing HKLM.
- **Admin-free?** Yes, if installed per-user and no machine-wide registration required.
- **Genuine IE frame?** No. This is not "rendering inside genuine IE" and must not be described as such.
- **Verdict:** **Most realistic admin-free product architecture**, but it is a different product shape than "genuine IE loads ReB0rn BHO".

### E. WebBrowser control host (own process) + CEF routing
- A per-user host app can embed IE WebBrowser control (or Edge WebView2/CEF) and control navigation. This does not require IE BHO discovery.
- **Genuine IE browser UI?** No (host-owned). Also WebBrowser control uses IE engine internals and has compatibility/security baggage.
- **Verdict:** Possible per-user host pattern, but not genuine IE BHO integration.

## 3. What would need to be demonstrated before moving forward

For genuine IE BHO path:
1. DllMain/DllGetClassObject load-attempt evidence (instrumented DLL) showing IE actually loads or rejects the DLL.
2. A documented/supported per-user BHO discovery mechanism (not found in consulted official docs).
3. Genuine IE load/SetSite/Advise/BeforeNavigate2 on a supported target OS with admin-free registration.
4. If HKLM is required, it conflicts with the admin-free product requirement.

For admin-free product path:
1. Define product boundary: "IE Reborn standalone browser/app" vs "genuine IE integration".
2. Keep CEF/Chromium/Blink rendering in per-user host.
3. Do not claim genuine IE BHO integration.

## 4. Recommendation
- **Do not** spend more effort on blind registration experiments. Next technical step (if continuing BHO path) is diagnostic-only instrumentation (DllMain/GetClassObject logging + loader/ETW evidence) under an explicitly authorized disposable-runner experiment.
- **Product decision needed:** if admin-free is mandatory, genuine IE BHO is not currently a supported path; prefer the per-user standalone IE Reborn host architecture.
- **Do not weaken security/policies** to force BHO loading.

## 5. CEF integration status (unchanged)
- ReB0rn Engine = integration layer; CEF 156 = embedding framework; Chromium 156 = browser platform; Blink = rendering engine.
- No evidence of CEF rendering inside genuine IE.
- No evidence of genuine IE-originated authenticated IPC.
