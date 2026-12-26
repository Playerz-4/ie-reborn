# PHASE 7.3 FINAL REPORT â€” CEF Browsing Integration (C2)

**Date:** 2026-12-23  
**Scope:** C2 companion (`IE-Reborn/Development/companion/`) only.  
**No changes to:** `IE-Reborn/Original/`, C3, registry, BHO, IE/protected system files, sandbox settings.

## 1. Existing problems discovered (from code + prior logs)

- Manual IE address-bar navigation was only partially proven: COM `BeforeNavigate2` interception worked for programmatic `IWebBrowser2.Navigate`, but real GUI typing/Enter was not verified.
- Favorites click crash was reported but root cause was not evidenced in logs; possible risk areas: COM sink variant handling, re-entrant callbacks, address-bar `WM_SETTEXT` while IE is busy/focused.
- Back/Forward/Refresh/Stop were best-effort only (WinEventHook `EVENT_OBJECT_INVOKED` name match, English names); not GUI-verified.
- Multi-tab browser-per-tab existed, but visual per-tab restore/switch correctness was not fully user-verified.
- Address-bar sync could overwrite user input (guard existed for focus; needed to remain strict).
- No fallback when `BeforeNavigate2` was missed (e.g. some Favorites/navigation paths).
- No build/GUI test was possible in this session (no local VS toolchain; no interactive GUI verification performed here).

## 2. Files changed (this session)

- `Development/companion/src/companion_ie_com.h` â€” added `PollLocationChanges()`, URL-tracking state (`last_seen_url_`, `last_routed_url_`), vector/map includes.
- `Development/companion/src/companion_ie_com.cpp` â€” hardened `BeforeNavigate2` URL/VARIANT extraction; removed unsafe SEH `__try/__except`; added initial URL capture; added `PollLocationChanges()` fallback (detects IE LocationURL changes, stops Trident, routes to Chromium); improved WinEventHook command name matching (`startsWith`); improved detach cleanup.
- `Development/companion/src/companion_main_win.cpp` â€” timer now calls `PollLocationChanges()` after `Refresh()` (Favorites/missed-nav fallback); kept Bing normalization in navigation callback.

Not changed: `Development/companion/src/companion_tab_manager.*`, `companion_ie_sync.*`, `companion_window.*`, `companion_handler.*`, CMake, workflows, C3, Original.

## 3. Architecture implemented (C2, preserved)

```text
Genuine Internet Explorer (IEFrame)
  â”œâ”€ original UI (address bar/buttons/tabs/favorites)  [unchanged]
  â””â”€ ReB0rn C2 external companion (IERebornCompanion.exe, CEF sandboxed)
       â”œâ”€ IESyncController: finds IEFrame/content/tab HWNDs, positions overlay
       â”œâ”€ TabManager: one CEF browser per IE tab (TabWindowClass HWND key)
       â”œâ”€ IEComController: ShellWindows/IWebBrowser2 hook
       â”‚    â”œâ”€ BeforeNavigate2 -> cancel Trident nav -> route to CEF (Bing normalize)
       â”‚    â”œâ”€ PollLocationChanges fallback -> Stop Trident -> route to CEF
       â”‚    â””â”€ WinEventHook(EVENT_OBJECT_INVOKED) Back/Forward/Refresh/Stop (best-effort)
       â””â”€ CEF browser(s) render webpages in overlay over IE content area
```

Navigation tickets (Jade-inspired, lightweight): per-browser last-seen URL + last-routed URL guards prevent duplicate re-routing loops; BeforeNavigate2 cancel is the primary ticket/commit point. (Not a full persistent ticket store.)

## 4. Manual address-bar results

| Test | Result | Evidence |
|---|---|---|
| Manually type URL in IE address bar + Enter | **Not tested** (this session) | No GUI test run. Code path: BeforeNavigate2 should catch; PollLocationChanges fallback added. Prior programmatic navigate was routed (Phase 7.3 logs). |
| Manually type search query in IE address bar + Enter | **Not tested** | Same as above; `NormalizeUrlOrSearch()` converts non-domain text to `https://www.bing.com/search?q=...`. |
| Programmatic COM Navigate (regression evidence) | **Passed (prior evidence)** | `phase73-multitab.log`: `https://en.wikipedia.org/wiki/Main_Page` canceled+routed to CEF, HTTP 200. |
| Bing search URL routed (regression evidence) | **Passed (prior evidence)** | `phase73-1.log`: `https://www.bing.com/search?q=Minecraft` canceled+routed to CEF. |

## 5. Back/Forward/Refresh/Stop results

| Test | Result | Evidence |
|---|---|---|
| Back (IE toolbar) | **Not tested / partially implemented** | WinEventHook INVOKED name-prefix match implemented; CEF `GoBack()` called for active browser. No GUI evidence. |
| Forward (IE toolbar) | **Not tested / partially implemented** | Same; `GoForward()`. |
| Refresh (IE toolbar) | **Not tested / partially implemented** | Same; `Reload()`. |
| Stop (IE toolbar) | **Not tested / partially implemented** | Same; `StopLoad()`. |

Limitation: depends on accessible INVOKED events/name (English). If IE/Trident has no history because navigations are canceled, IE-native buttons may not emit usable events; CEF owns real history.

## 6. Favorites results

| Test | Result | Evidence |
|---|---|---|
| Click Favorite opens in CEF | **Not tested** | BeforeNavigate2 should catch; PollLocationChanges fallback added (stops Trident, routes URL). |
| Favorites crash fixed | **Not verified** | Hardened COM variant handling and removed SEH; no repro/crash dump captured in this session. |

## 7. Multi-tab results

| Test | Result | Evidence |
|---|---|---|
| 3 tabs / independent CEF browsers | **Passed (prior smoke evidence)** | `phase73-multitab.log`: 3 tabs detected, 3 browsers created, 3 COM advises. |
| Switch tabs shows correct page | **Partially implemented / not GUI-verified** | TabManager shows/hides active browser and resizes active browser; active tab detection by visible TabWindowClass. No manual visual confirmation this session. |
| New tab creation | **Passed (prior smoke evidence)** | browser_id=4 created for new TabWindowClass. |
| Tab close releases browser | **Partially observed** | Prune closed missing tab/browser in prior smoke log; full clean-close lifecycle not formally verified. |
| Independent histories | **Implemented by design** | One CEF browser per tab; not GUI-verified. |

## 8. Security and sandbox status

- CEF sandbox/bootstrap preserved (`CEF_USE_BOOTSTRAP`, `no_sandbox=0`, sandbox_info required) â€” **unchanged**.
- No `--no-sandbox`, no security-feature disabling.
- No process injection, no DLL injection, no BHO, no registry modifications, no admin requirement.
- No protected Windows/IE components modified.
- COM hook uses out-of-process ShellWindows + `SetWinEventHook(WINEVENT_OUTOFCONTEXT)`.
- Risk note: `PollLocationChanges()` calls `IWebBrowser2::Stop()` on navigated IE browser object (COM automation) to prevent Trident takeover; this is not injection/patching but does control the IE automation object.

## 9. Remaining bugs / not verified

- Real GUI manual address-bar typing + Enter (URL and plain search) not verified.
- Favorites click/crash not reproduced/fixed with evidence.
- IE toolbar Back/Forward/Refresh/Stop not GUI-verified.
- Visual per-tab switching correctness not confirmed by user.
- Minimize/restore explicit evidence not captured.
- Close IE -> companion exits cleanly, no orphaned processes (not verified this session).
- Trident may still momentarily start navigation before cancel (C2 limitation).
- Locale-dependent command-name matching for WinEventHook.
- Overlay/content-area only; not native in-process embed (C2 architectural limit).

## 10. Logs/screenshots from actual GUI tests

- **This session:** none (no build/GUI run performed).
- **Prior evidence available:** `phase73-sync.log`, `phase73-nav.log`, `phase73-multitab.log`, `phase73-1.log` (referenced in `Documentation/PHASE7.3-IE-WINDOW-SYNCHRONIZATION.md`).

## Mandatory test status summary

| Test | Status |
|---|---|
| Manually type a URL | Not tested |
| Manually type a search query | Not tested |
| Press Back | Not tested |
| Press Forward | Not tested |
| Press Refresh | Not tested |
| Press Stop | Not tested |
| Click a Favorite | Not tested |
| Switch tabs | Partially implemented / not GUI-verified |
| Open three tabs | Passed (prior smoke) |
| Close a tab | Partially observed (prior smoke) |
| Navigate repeatedly | Partially passed (prior programmatic smoke) |
| Minimize and restore IE | Partially observed (foreground hide/show prior); IsIconic not explicitly evidenced |

## Completion statement

**Not complete.** Code hardening/fallbacks were added for the reported navigation/Favorites/command issues, but no local build or real GUI verification was performed in this session. A GUI test pass on a built artifact is required before claiming the mandatory tests pass.

## 13. Build & Real GUI Verification Session (2026-12-23, this environment)

### Build result
- **Status:** BLOCKED (local build not possible; CI not triggered)
- **Local toolchain check:** cmake present (C:\Program Files\CMake\bin\cmake.exe); **no MSVC compiler/build tools** (cl.exe/msbuild not found; no VS 2022/Build Tools detected). CEF SDK sources/archives present under Development/cef/.
- **CEF archive integrity (local):** SHA256 verified against workflow pins:
  - cef64-full.tar.xz = F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE (matches)
  - cef32-full.tar.xz =  B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C (matches)
- **GitHub Actions:** workflow exists (.github/workflows/build-companion.yml, workflow_dispatch, windows-latest, x86+x64, pinned CEF SHA256). Not triggered from this session because workspace is not a configured git repo with GitHub Actions credentials here; no permissions were bypassed.
- **Built artifacts for current modified source:** none found (no IERebornCompanion.exe produced locally).

### Application launch / GUI tests
- **IE availability:** C:\Program Files\Internet Explorer\iexplore.exe present (file version 11.00.26100.9168).
- **Launch test:** NOT TESTED (no built companion artifact for current source).
- **Manual GUI tests (address bar typing, Back/Forward/Refresh/Stop buttons, Favorites clicks, tab switching visuals, minimize/restore, close/cleanup):** NOT TESTED / BLOCKED — cannot build current source locally and cannot perform interactive human GUI verification from this agent session. Programmatic-only checks would not satisfy the report criteria.

### Mandatory test results (this session)
| Test | Status | Evidence |
|---|---|---|
| CEF companion builds successfully | BLOCKED | No local MSVC toolchain; CI not triggered |
| Genuine IE Reborn launches | NOT TESTED | No built current artifact |
| Manual address-bar URL typed + Enter | NOT TESTED | No GUI run |
| Manual Bing search typed + Enter | NOT TESTED | No GUI run |
| Back | NOT TESTED | No GUI run |
| Forward | NOT TESTED | No GUI run |
| Refresh | NOT TESTED | No GUI run |
| Stop | NOT TESTED | No GUI run |
| Favorites work without crashing | NOT TESTED | No GUI run |
| Multiple tabs show correct webpages | NOT TESTED | No GUI run (prior smoke showed 3-tab browser creation only) |
| Minimize/restore | NOT TESTED | No GUI run |
| Shutdown leaves no orphaned processes | NOT TESTED | No GUI run |
| CEF sandbox remains enabled | PASS (code/config) | CMake enforces USE_SANDBOX ON/CEF_USE_BOOTSTRAP; runtime requires sandbox_info; prior logs showed 
o_sandbox=0 |

### Bugs fixed in source (unbuilt/unverified)
- Added IEComController::PollLocationChanges() fallback to route missed IE navigations (including possible Favorites paths) to CEF and stop Trident.
- Hardened BeforeNavigate2 variant/URL handling.
- Added duplicate-navigation guards.

### Remaining problems
- Build/GUI verification still required on a real built artifact.
- All mandatory GUI behaviors remain unproven for the current source.
- Back/Forward/Stop still depend on best-effort WinEventHook name matching.

### Completion
Phase 7.3 remains **INCOMPLETE**. Build+real GUI verification is blocked in this environment.

## 14. GitHub Actions Build Results

### Repository / workflow inspection
- **Git repository (source of truth used):** `https://github.com/Playerz-4/ie-reborn` (GitHub repo). Local workspace `C:\Users\stum2017014310\IE-Reborn` is not a git repo; build was executed from GitHub repo per instruction.
- **Workflow:** `.github/workflows/build-companion.yml`
- **Trigger:** `workflow_dispatch` (manual)
- **Permissions:** `contents: read`
- **Runner/matrix:** `windows-latest`, x86 (`Win32`) and x64 (`x64`)
- **CEF pin/verification:** official Spotify CDN CEF 156.0.35+gee5e2fa+chromium-156.0.8078.149; SHA256 pinned/verified (`x86 0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C`, `x64 F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE`).
- **Sandbox/build config:** `-DUSE_SANDBOX=ON -DUSE_ATL=OFF`; verify step checks PE arch/exports/runtime files/SHA256.

### Source compiled
- Branch: `phase73b-nav-fallback` (pushed with user authorization)
- Commit: `fa1f0ca` — "Phase 7.3B: add COM location fallback and harden navigation routing"
- Files included: `Development/companion/src/companion_ie_com.h`, `companion_ie_com.cpp`, `companion_main_win.cpp` (PollLocationChanges + BeforeNavigate2 hardening + duplicate-route guards).

### Execution status
- **Workflow run:** PASS — https://github.com/Playerz-4/ie-reborn/actions/runs/51281424269
- **Date:** 2026-12-23 (GitHub Actions)
- **Result:** `Companion (x64)` ✓ 3m47s, `Companion (x86)` ✓ 3m47s (all steps passed, including PE/exports/runtime/SHA256 verification)

### Results
| Architecture | Status | Artifact | Key files (size) | SHA256 (from build/hashes-*.txt) |
|---|---|---|---|---|
| x64 | PASS | `IERebornCompanion-x64` (192,501,005 bytes) | `IERebornCompanion.exe` (4,352,000 bytes), `IERebornCompanion.dll` (844,800 bytes) | exe `27bd482a2feeb8ebf785f496511b6ae0b0ce5461411f8df5c37a504873ec9d7d`, dll `87dd1b8f7af7530ee752e204d68bfbd6bee324cf3eee090027231222956b4fbb` |
| x86 | PASS | `IERebornCompanion-x86` (170,316,334 bytes) | `IERebornCompanion.exe` (2,743,808 bytes), `IERebornCompanion.dll` (731,136 bytes) | exe `9e46bd166f92474451e29b3457331aac271324cf938ad4beb4757e381bdf5215`, dll `d6e6be0f789cd714c4017cdda0f36ca45d6122e0b21d3c8bc9478ee7a5df97cf` |

Artifacts/logs downloaded locally to: `IE-Reborn/Development/build/gh-51281424269/` (includes full `build/hashes-x64.txt` / `build/hashes-x86.txt` and logs).

### Build errors/fixes
- No build errors. No workflow/security changes required.

### Blockers
- Build milestone complete for current source. **Phase 7.3 is still NOT complete**: real IE GUI verification remains mandatory (manual address bar typing + Enter, Bing search, Back/Forward/Refresh/Stop, Favorites click/no crash, 3-tab switching, minimize/restore, clean close/no orphaned CEF processes).


## 15. Architecture Change Request Audit (Jade-style BHO + ActiveX DocObject + Vega) — 2026-12-23

**Request:** replace C2 CEF overlay direction with Jade-style architecture (ReB0rn BHO + Navigation Router + Navigation Tickets + ActiveX DocObject + Vega Host + Vega + Bridge).

**Audit result:** **BLOCKED / NOT IMPLEMENTED** (constraint conflict).

- Existing C2 (CEF companion) remains intact and is the only built/partially-tested path. No C2 files replaced.
- Jade-style BHO/ActiveX/DocObject/MIME/COM registration requires registry/COM registration and likely admin/Protected Mode configuration (per Development/C3/C3_FEASIBILITY_REPORT.md and C3_EXTENSION_FEASIBILITY.md).
- This conflicts with established hard constraints: **no BHO, no DLL/process injection, no registry modifications, no COM registration, no admin privileges, no protected IE/system component modification, no sandbox disabling**.
- Vega is also not proven extension-ready for the CRX/MV3 goal (C3-0/2 findings), and its license/provenance/build path is not approved.
- Therefore Phase 7.3 cannot be switched to BHO+ActiveX+Vega in this environment without explicit constraint relaxation and approvals. No BHO/ActiveX/registry/COM registration was performed.

**Status:** Implemented=NO, Built=NO, Tested=NO, Blocked=YES.

## 16. Owner-Approved Architecture Change Acknowledgement (2026-12-23)

- Project owner explicitly approved Jade-style Phase 7.3 direction: **BHO + Navigation Router + Navigation Tickets + ActiveX DocObject + Vega Host + Vega + Bridge**.
- Installation policy (strict): **PER-USER ONLY** (HKCU/AppData where supported), **no HKLM**, **no admin**, no machine-wide config, no Protected Mode bypass.
- Feasibility audit updated (see BHO_FEASIBILITY_REPORT.md, ACTIVEX_DOCOBJECT_REPORT.md, VEGA_INTEGRATION_REPORT.md, NAVIGATION_ROUTER_REPORT.md, PER_USER_INSTALLATION_REPORT.md, REBORN_ARCHITECTURE.md).
- No major implementation started before audit. No registration performed on this machine. No Original/C2/C3 modified.

Current implementation status for Jade-style components: **UNIMPLEMENTED/BLOCKED pending per-user feasibility proof + approved build/provenance**. C2 CEF path remains preserved and previously built.

## 17. Phase 7.3B — C++ Build Verification & Per-User COM Feasibility (2026-12-23)

**Scope:** Development/Phase73/ compile/validation only. No registration/install. No HKLM/admin. No Vega download. No Original/C2/C3 modified.

### C++ compile (GitHub Actions, compile-only)
- Workflow: .github/workflows/build-phase73-foundation.yml
- Failing run: https://github.com/Playerz-4/ie-reborn/actions/runs/51289191618 (missing docobj.h for IOleCommandTarget/OLECMD)
- Fix: 2aa8ac on phase73b-com-foundation (added #include <docobj.h>)
- Passing run: https://github.com/Playerz-4/ie-reborn/actions/runs/51289514361
- Result: **PASS** (compile-only)
  - x86: eborn_phase73_bho.lib (52,534 B), eborn_phase73_activex.lib (55,334 B), eborn_phase73_host.lib (30,788 B)
  - x64: eborn_phase73_bho.lib (65,578 B), eborn_phase73_activex.lib (59,764 B), eborn_phase73_host.lib (78,792 B)

### Python tests (re-run)
- py -3 -m unittest tests.test_router tests.test_tickets tests.test_bridge_messages (Development/Phase73)
- **PASS** — 19 tests OK.

### COM validation
- BHO source: reviewed, compiles x86/x64. Not registered/loaded in IE. (**BUILT/REVIEWED, runtime UNVERIFIED**)
- ActiveX DocObject source: reviewed, compiles x86/x64. Not registered/activated in IE. (**BUILT/REVIEWED, runtime UNVERIFIED**)

### Per-user registration feasibility
- **No registration performed.** HKCU-only plan/results documented in PER_USER_COM_FEASIBILITY_RESULTS.md / PER_USER_REGISTRATION_TEST_PLAN.md.
- HKCU BHO load by genuine IE: **UNVERIFIED/HIGH RISK**.
- HKCU ActiveX DocObject/MIME activation: **UNVERIFIED**.
- Protected Mode per-user compatibility: **UNVERIFIED**.
- No HKLM/admin fallback allowed.

### Integration contract status
- BHO -> Router -> Tickets -> ActiveX/DocObject/VegaHost contract defined (see PHASE_7_3B_BUILD_REPORT.md), not implemented end-to-end.

### Overall Phase 7.3 status
- **INCOMPLETE / BLOCKED for real IE integration.** Compile foundation exists; genuine-IE per-user COM load/activation and Vega integration remain unproven.

## 18. Phase 7.3C — Genuine IE COM Activation & Integration (2026-12-23)

**Scope:** Stage A assessment + source-level handoff wiring. No HKCU/HKLM registration performed. No admin. No Vega. No Original/C2/C3 modified.

- **Stage A (assessed):** Genuine IEFrame windows present and COM-accessible via ShellWindows/IWebBrowser2 (real IE windows observed). New iexplore.exe about:blank launch redirected to Edge in one test (environment caveat). See GENUINE_IE_AVAILABILITY_REPORT.md.
- **Stage B/C (BHO/ActiveX activation):** NOT TESTED. No HKCU writes; no registerable COM DLL package; no explicit per-test registration authorization. See BHO_ACTIVATION_REPORT.md, ACTIVEX_ACTIVATION_REPORT.md, HKCU_COM_TEST_REPORT.md.
- **Stage D (source integration):** BHO wired to C++ NavigationRouter + TicketStore; top-level BeforeNavigate2 route/ticket/cancel-only-after-handoff implemented. Compiles x86/x64 (run 51293227524). Runtime UNVERIFIED. See NAVIGATION_HANDOFF_REPORT.md.
- **Stage E (DocObject/Bridge):** message validation only; real IPC transport/auth/ticket ownership/process identity and Vega launch NOT IMPLEMENTED. See IPC_INTEGRATION_REPORT.md.
- **Tests:** Python 19 PASS; C++ x86/x64 compile PASS (51293227524). COM activation/genuine IE runtime tests NOT RUN.

**Phase 7.3C status: BLOCKED** (genuine IE activation not proven). Next safe step: build registerable per-user COM DLL artifacts (CI, no registration), get explicit per-test authorization, run reversible HKCU-only activation tests on controlled genuine-IE machine.

## 19. Phase 7.3C.1 — COM DLL Packaging & Activation Prep (2026-12-23)

**Scope:** package BHO/DocObject as registerable COM DLL artifacts (x86/x64), verify exports, add reversible HKCU-only registration utility. **No registry writes performed. No admin/HKLM/Vega. No Original/C2/C3 modified.**

- Code: phase73c1-com-packaging (Playerz-4/ie-reborn). Added COM server infra (DllMain/GetClassObject/CanUnloadNow/Register/Unregister, class factory, module refcount, prototype CLSIDs), .def exports, shared DLL CMake targets, Phase73RegTest HKCU-only confirm-before-write utility.
- CI build/export verification: https://github.com/Playerz-4/ie-reborn/actions/runs/51295073207 (**PASS** x86+x64). dumpbin confirmed machine type + 4 required exports for both DLLs.
- Artifacts (SHA256): x64 RebornBHO.dll 70144B 83FD4C4D...28A3, x64 RebornDocObject.dll 25088B E984A9E...481B1, x86 RebornBHO.dll 61440B A522519...CBA8, x86 RebornDocObject.dll 20480B 5F86815...145D.
- Python tests: 19 PASS.
- Genuine IE runtime activation (BHO SetSite/DWebBrowserEvents2/BeforeNavigate2; DocObject in-place activation): **BLOCKED/UNVERIFIED** — no explicit per-test HKCU registration authorization; utility not executed.

**Phase 7.3C.1 status: PARTIAL (packaging/exports BUILT). Runtime activation NOT proven.**

## 20. Phase 7.3C.2 — Genuine IE Runtime Activation & Verification (2026-12-23)

**Status: BLOCKED / NOT EXECUTED** (no explicit per-test HKCU registry-write authorization)

- Pre-checks (no writes): inspected ComModule/ClassFactory/BHO/DocObject/Phase73RegTest source; confirmed HKCU-only registration/unregister paths (no HKLM). Dry-run plan reviewed. CLSID collision check (read-only): both prototype CLSIDs absent in HKCU/HKLM Classes/WOW6432Node/BHO keys.
- CI artifacts verified (prior): run 51295073207 PASS x86/x64, exports+machine types confirmed.
- Python tests re-run: 19 PASS.
- Runtime activation NOT executed: no BHO SetSite/DWebBrowserEvents2/BeforeNavigate2 test, no DocObject in-place activation test, no HKCU apply/cleanup performed.
- Protected Mode: UNVERIFIED (no bypass; no test).

**Blocker:** explicit per-test authorization to write HKCU keys was not provided. Per instructions, stopped before registry writes.

## 21. Phase 7.3C.3 — BHO Runtime Activation (dry-run only) (2026-12-23)

**Status: BLOCKED / NOT EXECUTED** (stopped at mandatory authorization checkpoint; no registry writes)

- Verified BHO DLLs (CI 51295073207): x64 70144B 83FD4C4D..., x86 61440B A522519..., exports OK, CLSID {D7A4B8C1-6D31-4F2A-9E55-100000000001}.
- Copied DLLs to %LOCALAPPDATA%\IE-Reborn\bin\x64\RebornBHO.dll and ...\x86\RebornBHO.dll (hash match). No registration.
- Genuine IE process mix observed: 64-bit frame + 32-bit tab processes.
- HKCU-only dry-run plan prepared (4 keys/values for BHO; cleanup limited to those keys). No CLSID/BHO key collisions found.
- **No apply performed.** No SetSite/DWebBrowserEvents2/BeforeNavigate2 runtime evidence.

Blocker: explicit per-test authorization to write HKCU keys not provided; Phase73RegTest.exe not available locally from downloaded artifacts.

Update (same phase, prep complete): dry-run plan documented, x86 DLL+utility hashes verified, collisions none. **Final status: PREPARED — AWAITING USER AUTHORIZATION.** No registry writes performed.

## 22. Phase 7.3C.3.1 — Execution Blocker Investigation (2026-12-23)

**Status: PARTIALLY RESOLVED — SOURCE VERIFIED, EXECUTION STILL BLOCKED** (no registry writes)

- Investigated Access is denied for Phase73RegTest.exe (x86, CI 51298984268, 48128B). File exists (no ADS/Zone.Identifier); NTFS ACL grants user access.
- **Evidence:** Windows Defender Exploit Guard (ASR) Event 1121 blocked execution/read of the exe (rule IDs C1DB55AB-C21A-4637-BB3F-A12568109D35,  1443614-CD74-433A-B99E-2ECDC07BFC25, IT-admin managed). Events show blocked plan bho ... execution and blocked hash/signature/read inspection.
- No local MSVC toolchain available (only CMake/Python); cannot build locally. No policy-compliant workaround.
- Source review confirms HKCU-only, no HKLM, no elevation, narrow cleanup, plan has no writes; but this is not equivalent to execution.
- No registry writes/BHO registration performed. User authorization checkpoint remains required and unresolved.

## 23. Phase 7.3D — Vega Chromium Host Integration (source-only) (2026-12-23)

**Status: SOURCE-ONLY PROGRESS — NO RENDERER LAUNCHED, NO GENUINE IE EMBEDDING**

Branch phase73d-vega-host (51d53ca, 1ce6ddd). Component statuses:
- Vega provenance/licensing: BLOCKED / UNRESOLVED (no source/binary/licensing decision; VegaProcess::launch() refuses unverified binaries).
- Host interface / Vega Host / process management: PARTIALLY IMPLEMENTED (source-only): VegaConfig.h, VegaLifecycle.h, VegaProcess.h/.cpp, VegaHost.h/.cpp (state machine, guarded launch, per-user pipe/profile naming, exit polling, sandbox=True enforced).
- Secure IPC bridge: SOURCE-ONLY / PARTIALLY IMPLEMENTED (BridgeProtocol.h, ipc_policy.py); **NOT authenticated IPC** (no OS named pipe/ACL/client identity proof).
- Window embedding: SOURCE-ONLY / UNVERIFIED (HostWindowContract.h).
- Navigation integration: SOURCE-ONLY / PARTIALLY IMPLEMENTED (HostNavigationRequest + ticket field required, single-use ticket checks; no end-to-end navigation).

Verification: Python 30 PASS (19 existing + 11 new); CI 51307077191 x86+x64 build + Phase73HostTests.exe PASS (phase73_host_tests_ok). No registry writes, no HKLM/admin, no sandbox disable, no Vega download, no Jade GPL-3.0 code copied. Phase 7.3C remains blocked by Defender ASR.

## 24. Phase 7.3D.1A - Vega Source, Chromium Provenance and Licensing Audit (2026-12-23)

**Status: CONDITIONALLY APPROVED - LICENSING REVIEW REQUIRED** (investigation/documentation only; no download, build, launch, or registry change)

Verified from read-only local arkmage2/Jade research clone (HEAD 2de4f2ef6fc30bfd516f862fa65f651ee1e72487) + ChromiumDash:
- Vega is NOT a standalone repo: it is Chromium 160.0.8166.0 (branch 8166, commit 2618d6374589d9c37d46949b0d3d19eca029e81a) content_shell.exe built with Jade's 26-patch set and staged as vega.exe.
- Upstream: https://github.com/arkmage2/Jade (owner arkmage2, GPL-3.0, created/pushed 2026-12-20, not archived, tag Public_testing / Release 1.0.10).
- Patches verified at manifest level (0001-chromium.patch 1013 paths; 25 dependency patches); adds ModernIEPipeClient, adblock, loopback, Flash, jade_legacy_x64; strips --no-sandbox and --ignore-certificate-errors.
- Licenses: Jade LICENSE = GPLv3 (also MSI EULA); Chromium root LICENSE at exact commit = BSD-style 3-clause; no separate Vega license. GN enables proprietary_codecs=true, ffmpeg_branding="Chrome", enable_widevine=true; third-party/codec/CDM/excluded-binary licenses UNVERIFIED.
- Jade upstream supports XP SP3-8.1 and explicitly blocks Windows 10/11; HKLM/Elevation Policy/Root CA installer patterns conflict with IE Reborn constraints.
- ReB0rn compatibility documented (no interface changes): VegaHost.h, VegaProcess.h, VegaLifecycle.h, HostWindowContract.h, BridgeProtocol.h, HostNavigationRequest; launch guard preserved.
- Decision rationale: provenance RESOLVED, licensing UNRESOLVED -> CONDITIONALLY APPROVED - LICENSING REVIEW REQUIRED (does not authorize download/integration). Phase 7.3E not started.
- Reports: Development/Phase73/reports/{VEGA_REPOSITORY_IDENTIFICATION_REPORT,VEGA_CHROMIUM_PROVENANCE_REPORT,VEGA_LICENSE_AUDIT,VEGA_THIRD_PARTY_SBOM,VEGA_REDISTRIBUTION_ASSESSMENT,VEGA_ALTERNATIVES_COMPARISON,PHASE_7_3D1A_FINAL_REPORT}.md

## 25. Phase 7.3D.1B - Windows Compatibility and Clean-Room Renderer Feasibility (2026-12-23)

**Status: INVESTIGATION ONLY — CLEAN_ROOM_REBORN_EMBEDDER_RECOMMENDED** (no download/build/launch/integration; no registry changes)

Verified facts:
- Renderer runtime vs IE hosting are separate: Chromium/CEF-based renderer runtime is feasible/expected on Windows 11 (Windows 10+ baseline; CEF 156 already staged). Genuine IE desktop app is retired/unsupported on Win11 (COM-launched residual frame observed); IE ActiveX DocObject/BHO hosting remains UNRESOLVED/BLOCKED (ASR Event 1121 / no authorized HKCU registration test / no DocObject proof).
- Official Chromium Content Shell: BSD-style Chromium source, sandboxed, per-user data dir possible, but raw Chromium build is very heavy (VS 2026+Win11 SDK+depot_tools+GN/Siso, ~100GB) and content_shell is a test embedder (no turnkey embedding/CRX runtime). Infra feasibility LOW on this machine.
- Jade/Vega: GPL-3.0, Win10/11 explicitly blocked, HKLM/admin/Root-CA/Low-Rights-Elevation-Policy installer — INCOMPATIBLE with project constraints. Not approved.
- Clean-room ReB0rn embedder (no Jade code; BSD Chromium/CEF base): best fit for existing VegaHost/VegaProcess/VegaLifecycle/BridgeProtocol/HostWindowContract and per-user/sandbox constraints; high effort but architecturally realistic. CEF 156 is the lowest-risk existing BSD baseline.
- Extension runtime: no genuine CRX/MV2/MV3 runtime in Content Shell/CEF-alloy/Jade; //extensions embedder migration is active upstream but not turnkey. No fake extension support.

Unresolved: Win11 genuine IE hosting proof, full third-party SBOM/codec/Widevine terms for selected renderer, named-pipe ACL/PID auth implementation, branch-specific Chromium toolchain, chosen BSD baseline (CEF 156 vs newer).
Reports: Development/Phase73/reports/{CHROMIUM_CONTENT_SHELL_FEASIBILITY,REBORN_CLEAN_ROOM_EMBEDDER_REPORT,JADE_VEGA_COMPATIBILITY_REPORT,WINDOWS_11_COMPATIBILITY_REPORT,PER_USER_RENDERER_FEASIBILITY,CHROMIUM_EXTENSION_RUNTIME_FEASIBILITY,REBORN_RENDERER_ARCHITECTURE_COMPARISON,PHASE_7_3D1B_FINAL_REPORT}.md

## 26. Phase 7.3D.2 - Clean-Room Renderer Baseline Selection (2026-12-23)

**Status: INVESTIGATION ONLY — CEF_156_RECOMMENDED** (no download/build/install/launch; no registry changes)

Selected baseline: **CEF 156 (branch 8078, Extended)** 156.0.35+gee5e2fa+chromium-156.0.8078.149 (CEF commit ee5e2fa6b9f1e76853dbb0e88f866bbbca58ee78, Chromium 156.0.8078.149 @ 9f3bdf990179fe1c34dbeb23fef51d8b854c6410). Local x86/x64 packages present; C2 CI pins official Spotify CDN SHA256s and builds with USE_SANDBOX=ON (PASS x86/x64, run 51281424269).

Comparison (verified/estimated):
- CEF 156: Win10+ deployment, BSD license + CREDITS present, sandbox bootstrap proven in C2, per-user file deployment feasible, x86/x64, best fit for existing VegaHost/VegaProcess/VegaLifecycle/BridgeProtocol/HostWindowContract with no redesign. Disadvantages: Extended support window ends per CEF schedule (last refresh Jan 4 2027); no genuine CRX/MV3 runtime; codec/Widevine redistribution review still needed.
- Newer CEF: 160/8195 is Beta (newer but not stable); 158/8127 is legacy/unsupported; 156 is newest supported non-beta Extended branch. Upgrade path requires re-pin/SHA256/CI smoke.
- Direct Chromium Content API: clean-room possible but very high build/CI/maintenance/security-integration cost; not feasible on current infra (no local MSVC; Chromium checkout too large for normal CI).

Security/deployment: sandbox must remain enabled (no --no-sandbox); no Protected Mode/policy bypass; named-pipe OS ACL/PID auth still not implemented (no authenticated IPC claim); per-user %LOCALAPPDATA%\IE-Reborn\ layout feasible. Genuine IE Win11 ActiveX hosting remains separately unresolved/blocked (ASR C.3).

Reports: Development/Phase73/reports/{CEF_156_BASELINE_REPORT,NEWER_CEF_BASELINE_REPORT,CHROMIUM_CONTENT_API_BASELINE_REPORT,RENDERER_SECURITY_COMPARISON,RENDERER_PER_USER_DEPLOYMENT_COMPARISON,RENDERER_EXTENSION_COMPATIBILITY_REPORT,RENDERER_LICENSE_AND_REDISTRIBUTION_COMPARISON,REBORN_RENDERER_INTERFACE_COMPATIBILITY,RENDERER_BUILD_AND_CI_FEASIBILITY,PHASE_7_3D2_FINAL_REPORT}.md

## 27. Phase 7.3D.3 - CEF 156 Integration Design (2026-12-23)

**Status: INVESTIGATION/DESIGN ONLY — CEF_INTEGRATION_DESIGN_READY_WITH_BLOCKERS** (no CEF download/build/launch; no registry changes)

Designed CEF 156 integration (branch 8078, 156.0.35+gee5e2fa+chromium-156.0.8078.149) for approved architecture: Genuine IE -> ReB0rn BHO -> Navigation Router -> Navigation Tickets -> ActiveX DocObject -> ReB0rn Host Layer -> CEF 156 -> Modern Websites. Existing Vega-named components (VegaHost/VegaProcess/VegaLifecycle/BridgeProtocol/HostWindowContract) retained as ReB0rn-owned interfaces; no Jade Vega implied.

Design decisions: bootstrap same-exe sandbox model (CefExecuteProcess/CefInitialize with sandbox_info, no_sandbox=0, no --no-sandbox); one CEF browser per IE tab with ticket-gated navigation and per-tab identity; HostWindowContract parent/child HWND embedding; per-user %LOCALAPPDATA%\IE-Reborn\ (bin/runtime/profiles/cache/logs/config); named-pipe IPC design with SDDL ACL + client PID/SID + nonce (NOT implemented/tested — no authenticated-IPC claim).

Blockers: Phase 7.3C genuine IE BHO/DocObject runtime activation still blocked (ASR/authorization) for embedding proof; OS-level authenticated IPC implementation/testing required; codec/Widevine/third-party redistribution review required before shipping; CEF 156 support aging (planned upgrade path).

Reports: Development/Phase73/reports/{CEF_INITIALIZATION_DESIGN,CEF_PROCESS_ARCHITECTURE,CEF_BROWSER_INSTANCE_DESIGN,CEF_WINDOW_EMBEDDING_DESIGN,CEF_NAVIGATION_INTEGRATION_DESIGN,CEF_SECURITY_AND_SANDBOX_DESIGN,CEF_IPC_IMPLEMENTATION_DESIGN,CEF_PER_USER_DATA_DESIGN,PHASE_7_3E_IMPLEMENTATION_ROADMAP,PHASE_7_3D3_FINAL_REPORT}.md

## 28. Phase 7.3E.1A - CI Workflow Activation and Build Verification (2026-12-23)

**Status: COMPLETE** (implementation/CI correction; no renderer launch)

- Root cause of E.1 blocker: `build-phase73e-cef.yml` existed only on branch `phase73e1-cef-dependency` with `workflow_dispatch` only; GitHub did not expose it for dispatch by file name/default-branch lookup (HTTP 404). No CEF dependency/config issue.
- Fix: added scoped `push` trigger for `phase73e1-cef-dependency` (paths `.github/workflows/build-phase73e-cef.yml`, `Development/Phase73E/**`), commit `481186e`.
- CI run `51329674380` SUCCESS (https://github.com/Playerz-4/ie-reborn/actions/runs/51329674380).
- x86 job PASS (job 158573382658): CEF SHA256 `0B60D60A5C1CE71BE10C08E427756F45AFA6F3E118A353973FFAF6F9F4C2167C` verified; version macros 156.0.35/8078.149 verified; CMake configured; build linked `Phase73ECefCheck.exe`; PE `14C machine (x86)`; required runtime files present; artifacts uploaded.
- x64 job PASS (job 158573382089): CEF SHA256 `F6D9C8254B390ADCF5747D3FDF1D09E245A435C0DBB07831D9A46979848195EE` verified; version macros 156.0.35/8078.149 verified; CMake configured; build linked `Phase73ECefCheck.exe`; PE `8664 machine (x64)`; required runtime files present; artifacts uploaded.
- Safety: `USE_SANDBOX ON` preserved; no `--no-sandbox`; no CEF launch/browser creation; no registry writes; no C2/C3/Original/Phase73D changes; no Jade GPL code.

Reports: `Development/Phase73E/reports/{CEF_CI_WORKFLOW_ACTIVATION_REPORT,CEF_CI_BUILD_VERIFICATION,PHASE_7_3E1A_FINAL_REPORT}.md`

## 29. Phase 7.3E.2 - CEF Initialization and Shutdown (2026-12-23)

**Status: COMPLETE** (implementation; real CEF init/shutdown smoke passed in CI; no browser)

- Implemented lifecycle manager/state machine: `UNINITIALIZED -> CONFIGURING -> INITIALIZING -> INITIALIZED -> SHUTTING_DOWN -> SHUTDOWN` (+ ERROR), with rejection of duplicate init, shutdown-before-init, invalid transitions, and reinit-after-shutdown.
- Implemented real CEF runtime wrapper: `CefExecuteProcess()` subprocess handling, `CefInitialize()`, `CefShutdown()`, per-user `%LOCALAPPDATA%\IE-Reborn\Phase73E` cache/root/log config, sandbox-required validation, no browser creation/navigation.
- Host uses C2-proven CEF bootstrap/sandbox model (`bootstrap.exe` loads `Phase73EHost.dll`, `RunWinMain` export; `USE_SANDBOX ON`; no `--no-sandbox`).
- CI run `51342195402` SUCCESS (https://github.com/Playerz-4/ie-reborn/actions/runs/51342195402), branch `phase73e1-cef-dependency` commit `f762f2e`.
- x86 job 158616056693 PASS: SHA256/version verified, CMake configured, built (`Phase73ECefCheck`, `Phase73ELifecycleStateTests`, `Phase73EHost`), unit tests PASS, runtime smoke PASS (exit 0, sandbox ON).
- x64 job 158616057138 PASS: same + smoke output `LIFECYCLE_SMOKE_START/state=CONFIGURING/init_ok=1/init_message=CEF initialized/state=INITIALIZED/shutdown_ok=1/shutdown_message=CEF shutdown complete/state=SHUTDOWN/LIFECYCLE_SMOKE_RESULT=PASS`.
- No browser created, no websites navigated, no registry writes, no Jade GPL code, no C2/C3/Original/Phase73D changes.

Reports: `Development/Phase73E/reports/{CEF_INITIALIZATION_IMPLEMENTATION,CEF_SUBPROCESS_IMPLEMENTATION,CEF_LIFECYCLE_STATE_MACHINE_REPORT,CEF_LIFECYCLE_TEST_REPORT,CEF_X86_X64_LIFECYCLE_BUILD_REPORT,PHASE_7_3E2_FINAL_REPORT}.md`

## 30. Phase 7.3E.3 - CEF Browser Instance Creation and Lifecycle (2026-12-23)

**Status: COMPLETE** (actual runtime implementation; browser creation/load/JS verified in CI; visual pixels not screenshot-verified)

- Implemented `Development/Phase73E/src/browser/` (`CefBrowserManager/Instance/Client`) with real CEF browser creation (`CefBrowserHost::CreateBrowser`, child HWND), lifecycle tracking, unique IDs, close/close-all guards, and handlers (`LifeSpan/Load/Display`).
- Added real smoke test (`Phase73EHost.exe --browser-smoke`): creates real Win32 host HWND, creates 2 CEF browser instances, loads controlled local `file:///` HTML page, verifies JS execution via title callback (`IE Reborn JS OK`), verifies independent close, then shuts down CEF after all browsers closed.
- CI run `51348370261` SUCCESS (https://github.com/Playerz-4/ie-reborn/actions/runs/51348370261), commit `d8b8c4f`.
- x86 job 158637251086 PASS: build + lifecycle unit tests + lifecycle smoke + browser manager tests + browser smoke PASS (`2 browsers created (ids 1,2), controlled page loaded, JS title observed, independent close verified, host HWND used`).
- x64 job 158637250200 PASS: same.
- Honesty: runtime browser creation/page load/JS/title callbacks PASS; visual pixel rendering NOT VERIFIED (no screenshot capture in CI).
- No IE integration, no external navigation, no registry writes, no `--no-sandbox` (sandbox/bootstrap ON), no C2/C3/Original/Phase73D/Jade GPL code changes.

Reports: `Development/Phase73E/reports/{CEF_BROWSER_MANAGER_IMPLEMENTATION,CEF_BROWSER_INSTANCE_LIFECYCLE,CEF_BROWSER_CALLBACKS_REPORT,CEF_BROWSER_RENDERING_VERIFICATION,CEF_MULTIPLE_BROWSER_TEST_REPORT,CEF_BROWSER_X86_X64_BUILD_REPORT,PHASE_7_3E3_FINAL_REPORT}.md`

## 31. Phase 7.3E.4 - Browser Host Integration and Window Management (2026-12-23)

**Status: COMPLETE** (actual runtime implementation; HWND/resize/visibility/cleanup verified in CI; visual screenshots not captured)

- Implemented reusable Win32 host container: `BrowserHostWindow` (real HWND create/show/hide/focus/resize/destroy), `BrowserHostLayout` (bounds calc), `BrowserHostController` (CEF child HWND attach, resize/WasResized, focus forwarding, visibility, close/cleanup).
- Extended smoke test to 2 independent host windows + 2 CEF browsers on controlled local page: verified parent-child HWND, resize/layout match, visibility toggle, focus calls/HWND validity, JS title still observed, independent close/cleanup, CEF shutdown after close.
- CI run `51352998848` SUCCESS (https://github.com/Playerz-4/ie-reborn/actions/runs/51352998848), commit `4155dc8`.
- x86 158653223359 PASS; x64 158653222914 PASS. Smoke (both): `PASS: 2 host HWNDs, 2 CEF browsers (ids 1,2), parent-child HWND verified, resize verified (984x711), visibility toggled, focus calls ok, independent close/cleanup verified, JS title observed`.
- Honesty: visual screenshot verification NOT TESTED (no CI screenshot capture). Focus foreground ownership not visually verified; focus API/HWND validity verified.
- No IE integration, no nav controls/tabs/extensions, no registry writes, no `--no-sandbox`, sandbox/bootstrap ON, no C2/C3/Original/Phase73D/Jade GPL changes.

Reports: `Development/Phase73E/reports/{CEF_HOST_WINDOW_IMPLEMENTATION,CEF_HWND_INTEGRATION_REPORT,CEF_RESIZING_AND_LAYOUT_REPORT,CEF_FOCUS_AND_VISIBILITY_REPORT,CEF_MULTIPLE_HOST_TEST_REPORT,CEF_HOST_CLEANUP_REPORT,CEF_HOST_X86_X64_BUILD_REPORT,PHASE_7_3E4_FINAL_REPORT}.md`

## 32. Phase 7.3E.5 - Browser Navigation Controls (2026-12-23)

**Status: COMPLETE** (actual CEF runtime implementation; x86/x64 CI + runtime smoke PASS)

- Implemented real navigation controller (`Development/Phase73E/src/navigation/BrowserNavigationController.*`, `NavigationState.h`) using CEF APIs (`LoadURL`, `GoBack/CanGoBack`, `GoForward/CanGoForward`, `Reload/ReloadIgnoreCache`, `StopLoad`); no fake history/simulation.
- Extended browser instance/client state tracking (URL, title, loading, can_go_back/forward, navigation errors) via CEF callbacks (`OnLoadingStateChange`, load/title handlers); `ERR_ABORTED` treated as intentional stop/cancel.
- Guards: URL validation (http/https/file, rejects malformed/empty/control chars/unsupported scheme), unknown/closed/shutting-down browser rejected, missing browser/frame rejected.
- Runtime smoke (controlled local `file:///` pages + `http://127.0.0.1:1/` failed-nav check): A->B->back->forward->reload->stop(post-nav usable) PASS, URL/title tracked PASS, invalid URL rejected PASS, failed nav error observed PASS, independent multi-browser nav PASS, closed-browser nav rejected PASS, host resize/visibility/focus/cleanup preserved PASS.
- CI run `51356924462` SUCCESS (https://github.com/Playerz-4/ie-reborn/actions/runs/51356924462), commit `c5be1e5`.
- x86 job 158666782574 PASS: lifecycle/host-layout/browser-manager/navigation unit tests + CEF navigation smoke PASS.
- x64 job 158666783135 PASS: same.
- No IE/BHO/ActiveX/DocObject integration, no address bar/tabs/bookmarks/extensions/profiles/IPC, no registry writes, no `--no-sandbox`, sandbox/bootstrap ON, no Original/C2/C3/Phase73D/Jade GPL changes.

Reports: `Development/Phase73E/reports/{BROWSER_NAVIGATION_IMPLEMENTATION,CEF_NAVIGATION_STATE_REPORT,CEF_BACK_FORWARD_REPORT,CEF_RELOAD_STOP_REPORT,CEF_NAVIGATION_ERROR_HANDLING,CEF_MULTIPLE_BROWSER_NAVIGATION_REPORT,CEF_NAVIGATION_RUNTIME_TEST_REPORT,CEF_NAVIGATION_X86_X64_BUILD_REPORT,PHASE_7_3E5_FINAL_REPORT}.md`

## 33. Phase 7.3E.6 - Bookmark/Favorites Crash Fix (2026-12-23)

**Status: BLOCKED** (original genuine-IE/C2 bookmark crash traced, not reproduced/fixed in frozen C2; Phase73E bookmark-safe navigation component implemented and CI-verified)

- Reported symptom: opening a bookmark shows IE crashed-page notification (genuine IE context).
- Investigation: no bookmark/favorites implementation exists in Phase73E/C3/Phase73/Phase73D. Only bookmark-related repo path found is C2 `Development/companion/src/companion_ie_com.cpp` `PollLocationChanges()` "missed event / favorites path" fallback (`wb->Stop()` then route to Chromium) — genuine IE/C2, frozen/out of scope.
- Original crash reproduced: NO (no genuine IE/C2 runtime in CI; C2 GUI verification still incomplete). Root cause live-confirmed: NO (trace only).
- Phase73E fix (real): added `src/bookmarks/BookmarkEntry.h`, `BookmarkNavigator.{h,cpp}` (validates URL/data; opens via existing `BrowserNavigationController`; rejects missing/malformed/invalid URL, unknown/closed/shutting-down browser; no bookmark data mutation). Added unit tests + real CEF runtime smoke extensions (valid file bookmark, multiple consecutive, after back/forward, while loading, missing/malformed/invalid scheme, HTTP/HTTPS request acceptance, no-instance, closed browser, after host destroyed, two independent instances).
- CI run `51363325725` SUCCESS (https://github.com/Playerz-4/ie-reborn/actions/runs/51363325725), commit `45bfcf0`.
- x86 job 158689019261 PASS; x64 job 158689018817 PASS. x64 smoke: `PASS: nav A->B->back->forward->reload->stop OK, URL/title tracked, invalid URL rejected, failed nav error observed, independent multi-browser nav ok, closed-browser nav rejected, bookmark open/validate/missing/malformed/closed/no-instance/multi-instance ok, resize/visibility/focus/cleanup ok (ids 1,2)`. x86 smoke exit/outcome: `BROWSER_SMOKE_EXIT_CODE=0`, `BROWSER_SMOKE_OUTCOME=success`.
- No IE/BHO/ActiveX/DocObject integration, no registry writes, no `--no-sandbox`, sandbox/bootstrap ON, no Original/C2/C3/Phase73D/Jade GPL changes.

Reports: `Development/Phase73E/reports/{BOOKMARK_CRASH_ROOT_CAUSE,BOOKMARK_NAVIGATION_FIX,BOOKMARK_URL_VALIDATION_REPORT,BOOKMARK_BROWSER_LIFECYCLE_REPORT,BOOKMARK_REGRESSION_TEST_REPORT,BOOKMARK_RUNTIME_TEST_REPORT,BOOKMARK_X86_X64_BUILD_REPORT,PHASE_7_3E6_FINAL_REPORT}.md`

## 34. Phase 7.4 - Bing Search and Suggestions (2026-12-23)

**Status: PARTIAL** (backend implemented and x86/x64 CI/runtime-verified; genuine IE search UI/live Bing suggestions endpoint/Add-Provider UI not integrated/verified)

- Implemented Phase73E search backend (no IE toolbar integration): `SearchProvider`/`SearchProviderManager` (add/edit/remove/default/validate/per-user config file `%LOCALAPPDATA%\IE-Reborn\SearchProviders.cfg`, no registry/admin), `SearchUrl` (`{searchTerms}` encoding/substitution/validation), `OpenSearchParser` (OpenSearch 1.1 import, untrusted data validated), `SuggestionsParser` (OpenSearch JSON + Bing-autosuggest-shaped `displayText`), `SuggestionsDropdownModel` (stale/loading/selection/close state), `SearchController` (real navigation via existing `BrowserNavigationController`).
- Real CEF runtime smoke: controlled local provider search submit (`cats & dogs`) navigated in CEF and title/URL observed; empty query rejected; invalid provider URL rejected. Existing lifecycle/host/navigation/bookmark tests preserved.
- Bing live suggestions endpoint: NOT VERIFIED. Bing Autosuggest API requires subscription key; no key embedded, no undocumented endpoint hardcoded. Default Bing provider has no suggestions URL configured.
- Not implemented: genuine IE search box/Aero dropdown UI integration, live network suggestions fetch/debounce against Bing, Add Provider UI/gallery UI, mouse-driven UI, OpenSearch live discovery UI.
- CI run `51399127963` SUCCESS (https://github.com/Playerz-4/ie-reborn/actions/runs/51399127963), commit `7b760b6`.
- x86 job 158813529483 PASS; x64 job 158813530373 PASS. Unit tests incl. `search_url_tests`, `search_provider_manager_tests`, `opensearch_parser_tests`, `suggestions_parser_tests` PASS; smoke PASS.
- No IE/BHO/ActiveX/DocObject integration, no registry writes, no `--no-sandbox`, sandbox/bootstrap ON, no Original/C2/C3/Phase73D/Jade GPL changes. Phase 7.5 not started.

Reports: `Development/Phase73E/reports/{SEARCH_PROVIDER_ARCHITECTURE,BING_SUGGESTIONS_IMPLEMENTATION,SEARCH_PROVIDER_MANAGER_REPORT,OPENSEARCH_IMPORT_REPORT,ADD_PROVIDER_IMPLEMENTATION,CLASSIC_SUGGESTIONS_DROPDOWN_REPORT,CEF_SEARCH_NAVIGATION_REPORT,SEARCH_SECURITY_AND_PRIVACY_REPORT,SEARCH_X86_X64_BUILD_REPORT,PHASE_7_4_FINAL_REPORT}.md`

## 35. Phase 7.5 - Genuine Internet Explorer Integration (2026-12-23)

**Status: BLOCKED** (investigation + skeleton implementation + CI compile/unit tests PASS; no genuine IE activation/rendering)

- Environment (read-only): `iexplore.exe`/`ieframe.dll` present (x86/x64); BHO registry keys exist. Presence does not prove Win11 IE activation/embedding. Prior ASR blocker remains (Event 1121 rules `C1DB55AB...`, `01443614...`); no registry writes/policy bypass.
- Implemented (Phase75, compile-only): `Development/Phase75/src/bho/RebornBHO.*` COM skeleton (`IUnknown`/`IObjectWithSite`/`IOleCommandTarget`, SetSite/Detach/refcount/QI; no DWebBrowserEvents2 sink, no registration/activation). `src/router/*` navigation ticket/router (URL validation, ticket states, route/cancel) with injectable callback. Unit tests: `bho_skeleton_tests`, `navigation_router_tests`.
- Not implemented/verified: genuine IE activation, BHO/DocObject registration, ActiveX DocObject host, live navigation interception, CEF-inside-genuine-IE rendering, authenticated IPC, genuine IE runtime tests, Bing suggestions live verification, IE search UI connection.
- Favorites crash: not reproduced; traced only to C2 `companion_ie_com.cpp` `PollLocationChanges()` favorites fallback (frozen/out of scope).
- CI run `51405111193` SUCCESS (https://github.com/Playerz-4/ie-reborn/actions/runs/51405111193), branch `phase75-ie-integration`, commit `622838e` (final report `2e015b1`). x86 158834373088 PASS; x64 158834372638 PASS.
- STOPPED before any registry changes. No HKCU/HKLM writes, no admin, no ASR/Defender/policy bypass, no `--no-sandbox`, no Original/C2/C3/Phase73D/Jade GPL changes.

Reports: `Development/Phase75/reports/{IE_ENVIRONMENT_COMPATIBILITY_REPORT,BHO_IMPLEMENTATION_REPORT,COM_INTERFACE_IMPLEMENTATION,NAVIGATION_ROUTER_IMPLEMENTATION,ACTIVEX_DOCOBJECT_IMPLEMENTATION,CEF_IE_LIFECYCLE_INTEGRATION,IE_HOST_WINDOW_INTEGRATION_REPORT,IE_SEARCH_INTEGRATION_REPORT,IE_FAVORITES_CRASH_INVESTIGATION,REGISTRATION_REQUIREMENTS_AND_BLOCKERS,IE_RUNTIME_TEST_REPORT,PHASE_7_5_FINAL_REPORT}.md`

## 36. Phase 7.5.1 - BHO Activation Feasibility and Genuine IE Environment Verification (2026-12-23)

**Status: BLOCKED** (BHO skeleton audited/fixed for safe compile gaps; env/ASR/registration blockers documented; no IE activation)

- Baseline inspected: `622838e` (Phase 7.5 skeleton) on `phase75-ie-integration`; 7.5.1 fixes `7cedeab`, `b122075`, `ebd5dcb`.
- BHO audit fixes (safe, no registry/activation): added class factory (`IClassFactory`), DLL exports (`DllMain/DllGetClassObject/DllCanUnloadNow` + .def), CLSID constant `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (not registered), server lock/object tracking. DWebBrowserEvents2/BeforeNavigate2 sink still missing.
- CI 51409995356 SUCCESS (x86 158851362880 PASS, x64 158851362385 PASS): BHO skeleton + COM/class-factory/refcount tests and navigation router/ticket tests pass.
- IE environment (read-only): iexplore.exe/ieframe.dll present (x86+x64); IE/ShellWindows CLSIDs present; HKCU/HKLM/ WOW6432Node BHO keys exist; ReB0rn CLSID not registered (expected). File/COM-key presence does not prove IE activation/BHO load.
- Defender ASR (confirmed): Event 1121 rule `01443614-CD74-433A-B99E-2ECDC07BFC25` blocked `Phase73RegTest.exe` (PowerShell, SESE\stum2017014310) on 2026-12-23T09:48:42/48Z. No ASR/Defender bypass attempted.
- Registration requirements documented (HKCU-only, x86/x64 notes); no HKCU/HKLM writes performed. Genuine IE activation/BHO load/live navigation interception: NOT VERIFIED.

Reports: `Development/Phase75/reports/{BHO_IMPLEMENTATION_AUDIT,BHO_COM_INTERFACE_VERIFICATION,IE_ENVIRONMENT_VERIFICATION,IE_ACTIVATION_COMPATIBILITY_REPORT,BHO_REGISTRATION_REQUIREMENTS,DEFENDER_ASR_BLOCKER_ANALYSIS,NAVIGATION_ROUTER_READINESS_REPORT,PHASE_7_5_1_FINAL_REPORT}.md`

## 37. Phase 7.5.2 - BHO Navigation Event Integration (2026-12-24)

**Status: IMPLEMENTATION-COMPLETE (mocked-COM tests PASS); genuine IE activation and live interception remain UNVERIFIED/BLOCKED**

- Baseline: `ee283c5` (`phase75-ie-integration`); Phase 7.5.2 commits `5225a08`, `cb97b88`, `577993b`, `6884b68`, `7bc3d47`, `a9a6bfa`, `c420bf8`. All prior commits and 7.5.1 reports preserved.
- Implemented dedicated `RebornEventSink` (`IDispatch`, `IUnknown`, `DIID_DWebBrowserEvents2`) with non-owning BHO back-pointer to prevent COM refcount cycles; `RebornBHO` extended with `IDispatch` QI, `BeforeNavigate2` (DISPID 250) reverse-`DISPPARAMS` handling, safe VARIANT/URL extraction and top-level frame check, and `IConnectionPointContainer::FindConnectionPoint`/`Advise`/cookie/`Unadvise` lifecycle (`SetSite` -> Advise -> events -> `SetSite(nullptr)`/dtor -> Unadvise -> Release).
- `NavigationRouter::HandleBeforeNavigate2` wired as the single routing decision point; `Cancel` is set only when router explicitly authorizes CEF routing. `NavigationTicket` extended with frame/top-level and tick metadata; duplicate/expiration/complete/fail/cancel handling added. Future IPC contract header `NavigationIpcContract.h` added (ticket/browser/status/error fields only; NO authenticated IPC transport implemented).
- CI 51531577291 SUCCESS (x86 job 159258962289 PASS, x64 job 159258961899 PASS): 7.5.1 `bho_skeleton_tests` PASS, 13 `navigation_router_tests` PASS, 16 labeled mocked-COM `bho_event_sink_tests` PASS.
- No registry writes, no BHO registration, no IE launch, no Defender/ASR/sandbox changes, no admin privileges. Genuine IE activation still blocked (no HKCU registration authorization; ASR Event 1121 rule 01443614-CD74-433A-B99E-2ECDC07BFC25 previously blocked Phase73RegTest.exe). Live navigation interception and authenticated IPC: NOT CLAIMED.

Reports: `Development/Phase75/reports/{BHO_EVENT_SINK_IMPLEMENTATION,DWEBBROWSEREVENTS2_INTERFACE_REPORT,COM_CONNECTION_POINT_IMPLEMENTATION,BEFORENAVIGATE2_IMPLEMENTATION,NAVIGATION_ROUTER_EVENT_INTEGRATION,NAVIGATION_TICKET_EVENT_INTEGRATION,BHO_EVENT_LIFECYCLE_REPORT,BHO_EVENT_TEST_REPORT,PHASE_7_5_2_FINAL_REPORT}.md`

## 38. Phase 7.5.3A - Authenticated Named-Pipe IPC (2026-12-24)

**Status: IMPLEMENTATION + CI-COMPLETE (mocked/unit tests PASS x86+x64); genuine IE activation/live interception NOT VERIFIED**

- Baseline: `02c8b05` (`phase75-ie-integration`, after 7.5.2); final Phase 7.5.3A code/report commits on `phase75-ie-integration`: `376bb9f` (code fix/stabilization) and `7b69282` (reports).
- CI: https://github.com/Playerz-4/ie-reborn/actions/runs/51565447881 **SUCCESS** (x86 job + x64 job). Preserved 7.5.1/7.5.2 tests pass (`Phase75BhoTests`, `Phase75NavigationRouterTests`, `Phase75BhoEventSinkTests`). New tests pass: `Phase75IpcProtocolTests` (88 checks), `Phase75IpcNamedPipeTests`, `Phase75IpcAuthTests`, `Phase75IpcNavigationTests`.
- Implemented single-chain IPC: `ReB0rn BHO -> NavigationRouter ticket (existing) -> BhoIpcBridge -> Windows named pipe -> IpcServer (auth/validation) -> CefHostIpcBridge -> router/ticket state`. No second routing system; BHO sends IPC only for `RouteDecision::kCancelAndRouteToCef` using the existing ticket/browser IDs.
- Transport: local message-mode overlapped named pipe, user-only SDDL (`O:<sid>G:<sid>D:P(A;;GA;;;<sid>)`), `PIPE_REJECT_REMOTE_CLIENTS`, per-user/per-session random pipe name, bounded connect/read/write timeouts, frame-size limits, clean disconnect/shutdown. Optional bootstrap file uses fresh restrictive DACL + DPAPI `CRYPTPROTECT_UI_FORBIDDEN` blob.
- Authentication: OS-derived client PID/SID/session/image via `GetNamedPipeClientProcessId`, `GetNamedPipeClientSessionId`, `OpenProcessToken`/`TokenUser`, `QueryFullProcessImageNameW`; no client-claimed identity trusted. CNG nonce/session IDs, DPAPI-protected session key, BCrypt HMAC-SHA256 proof over OS-bound transcript, replay/old-session/expiry rejection. Default same-PID duplicate-session rejection; navigation test harness explicitly disables duplicate-PID rejection only for same-process multi-client integration coverage (auth test still verifies default rejection).
- Protocol: 40-byte LE header (`RBOR`, v1, type, message_id, session_id, ticket_id, browser_instance_id, payload_length), strict type/version/length/UTF-8/URL/ID/duplicate-message validation; malformed/unauthorized/pre-auth navigation messages rejected before handler.
- BHO/host integration: async client writer/reader threads (no UI-thread blocking), in-flight timeout/disconnect/browser-shutdown ticket failure, host validates ticket/browser/URL/session ownership and rejects duplicates/mismatches. CEF host bridge is IPC handler only; no real CEF launch/rendering.
- Limitations/not claimed: no genuine IE BHO registration/activation/load, no live IE navigation interception, no CEF rendering proof, no `--no-sandbox`/sandbox disable/ASR bypass/registry writes. PID reuse TOCTOU remains a theoretical window mitigated by same-user DACL+SID/session/image checks. CEF/Chromium codec/Widevine/third-party legal review remains unresolved.

Reports (phase75-ie-integration): `Development/Phase75/reports/{IPC_ARCHITECTURE_IMPLEMENTATION,NAMED_PIPE_TRANSPORT_IMPLEMENTATION,IPC_CLIENT_AUTHENTICATION_REPORT,IPC_NONCE_HANDSHAKE_REPORT,IPC_MESSAGE_PROTOCOL_REPORT,BHO_IPC_INTEGRATION_REPORT,CEF_HOST_IPC_INTEGRATION,IPC_SECURITY_TEST_REPORT,IPC_STRESS_TEST_REPORT,PHASE_7_5_3A_FINAL_REPORT}.md`

## 39. Phase 7.5.3B - Admin-Free Genuine IE Integration Feasibility (2026-12-24)

**Status: BLOCKED** (genuine IE activation/rendering not achieved; no supported admin-free no-registry-write IE BHO/DocObject discovery method identified)

- Baseline: Phase 7.5.3A `7b69282` on `phase75-ie-integration` (authenticated IPC CI-complete). Phase 7.5.3B commits on `phase75-ie-integration`: `f1aac0e`, `9ac8c9e`, `097a9ab`, `e3839c6`, `8c979c1`, `8403fca`, `d79521c`.
- CI: https://github.com/Playerz-4/ie-reborn/actions/runs/51575384102 **SUCCESS** (x86 + x64). Preserved Phase 7.5.1/7.5.2/7.5.3A tests pass; new registration-free COM feasibility step passes.
- Read-only environment (no registry writes): `iexplore.exe`/`ieframe.dll` present (x86+x64); HKCU/HKLM/ WOW6432Node BHO keys exist; ReB0rn CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` not registered.
- Reg-free COM: **PASS (isolated harness only)**. `Phase75RegFreeComTests` proves activation-context manifest can `CoCreateInstance` the ReB0rn BHO and QI `IObjectWithSite`/`IOleCommandTarget` with no HKCR registration. **Not viable for genuine IE BHO/DocObject discovery** because IE enumerates BHOs/DocObjects via registry; iexplore.exe manifest/activation context cannot be modified.
- HKCU per-user COM/BHO registration: **admin-free in principle but registry-writing**; NOT attempted (phase constraint: no HKCU/HKLM writes, no registration without explicit authorization). Defender ASR Event 1121 rule `01443614-CD74-433A-B99E-2ECDC07BFC25` previously blocked related workflow (Phase 7.5.1 evidence).
- DocObject activation: no supported admin-free no-registry-write method identified; no DocObject server implemented/tested.
- Genuine IE BHO load / DWebBrowserEvents2 / real BeforeNavigate2 / real CEF host navigation / webpage rendering inside IE: **NOT TESTED/BLOCKED**.
- No HKCU/HKLM writes, no admin/UAC/ASR/policy bypass, no `--no-sandbox`, no sandbox disable, no Original/C2/C3 changes.

Reports (phase75-ie-integration): `Development/Phase75/reports/{ADMIN_FREE_IE_ACTIVATION_RESEARCH,REGISTRATION_FREE_COM_TEST_REPORT,HKCU_COM_FEASIBILITY_REPORT,BHO_ACTIVATION_FEASIBILITY,DOCOBJECT_ACTIVATION_FEASIBILITY,GENUINE_IE_RUNTIME_TEST_REPORT,CEF_HOST_INTEGRATION_REPORT,PHASE_7_5_3B_FINAL_REPORT}.md`

Closest viable path (requires explicit authorization): HKCU per-user COM+BHO registration (matching bitness) with admin/user-approved ASR/policy handling and rollback; then reuse existing BHO -> NavigationRouter -> authenticated IPC -> out-of-process CEF 156 host (sandbox enabled).

## 40. Phase 7.5.3C - Standalone CEF Host Runtime Integration (2026-12-24)

**Status: PARTIAL** (standalone CEF host/runtime + authenticated IPC smoke verified on CI x86/x64; genuine IE integration remains blocked)

- Baseline preserved: Phase 7.5.3A `7b69282` and Phase 7.5.3B `d79521c` on `phase75-ie-integration`. Phase 7.5.3C commits: `587143c`, `b9bddc0`, `e440480`, `26e5db1`, `8c9d13c`, `836df3c` (green CI code), `8ee2c5a` (reports/evidence).
- CI: https://github.com/Playerz-4/ie-reborn/actions/runs/51588587693 **SUCCESS** (x86+x64, commit `836df3c`). Passed: configure, build, `Phase75CNavigationBridgeTests`, `Phase75CIpcHostSmokeTests --ipc-host-smoke` (sandbox ON). Prior failures fixed: RouterDecision/RouterResult mismatch, missing CefDoMessageLoopWork include/x64 HMENU cast warning, wrong EXE-vs-bootstrap-DLL target type.
- Implemented (`Development/Phase75C/`, isolated): `RebornCefHostRuntime` (real CEF init/create/shutdown via existing Phase73E lifecycle/manager), `RebornNavigationBridge` (authoritative Phase75 router/tickets -> Phase73E BrowserNavigationController/CEF; no second router), `Phase75CHost` Win32 foundation (separate address/search boxes, Back/Forward/Refresh/Stop/Home/Favorites, tab strip + `+` placeholder, content host), real authenticated named-pipe IPC server handling navigation requests.
- Runtime smoke evidence (controlled local IPC test client, **NOT genuine IE**): CEF runtime initialized, real browser instance created (hidden host window), authenticated IPC connect + navigation request accepted by real host, clean shutdown. Sandbox/bootstrap model preserved (`CEF_USE_BOOTSTRAP`, `USE_SANDBOX ON`, no `--no-sandbox`).
- Not verified / incomplete: visual webpage screenshot/render proof; full multi-tab/profile wiring; back/forward/reload/stop UI runtime evidence; renderer-termination handling evidence; standard-user `%LOCALAPPDATA%` desktop startup; genuine IE-originated BHO->IPC->CEF traffic.
- Genuine IE BHO/DocObject activation remains **BLOCKED** (Phase 7.5.3B): no supported admin-free registry-free discovery; no registry/manifest/injection/ASR/UAC/policy bypass attempted.

Reports (phase75-ie-integration): `Development/Phase75C/reports/{CEF_HOST_RUNTIME_IMPLEMENTATION,REBORN_ENGINE_RUNTIME_INTEGRATION,REBORN_NAVIGATION_RUNTIME_INTEGRATION,IPC_CEF_HOST_INTEGRATION,STANDALONE_BROWSER_INTERFACE_REPORT,PER_USER_DEPLOYMENT_REPORT,PROFILE_RUNTIME_INTEGRATION,RUNTIME_TEST_REPORT,PHASE_7_5_3C_FINAL_REPORT}.md`

## 41. Phase 7.5.3D - Genuine IE BHO Activation & Full Integration (2026-12-24)

**Status: BLOCKED (genuine IE activation) / PARTIAL (software integration, CI green)**

- Baselines preserved: Phase 7.5.3A `7b69282`, Phase 7.5.3B `d79521c`, Phase 7.5.3C code `836df3c` / reports `8ee2c5a`, Section 40 `c071320`. Phase 7.5.3D commits (phase75-ie-integration): `8d0463b`, `c9af843`, `1cc630f`, `1b1b1a3`, `baec7ed`, `9779814`.
- CI (x86+x64, both SUCCESS): Phase75 https://github.com/Playerz-4/ie-reborn/actions/runs/51602007484 (`baec7ed`); Phase75C https://github.com/Playerz-4/ie-reborn/actions/runs/51602007584 (`baec7ed`, includes real CEF host + authenticated IPC smoke, sandbox ON, controlled client).
- Software work: audited current BHO (exports/CLSID/class factory/IObjectWithSite/IDispatch/DWebBrowserEvents2 connection point/Advise-Unadvise/BeforeNavigate2/top-level routing/ticket+IPC cleanup). Added per-user DPAPI bootstrap helper (`Phase75/src/ipc/IpcBootstrap.*`) and Phase75C host bootstrap publish/delete (`%LOCALAPPDATA%\IE-Reborn\ipc_bootstrap_v1.bin`, no registry writes). BHO auto-connect-on-SetSite experiment was reverted after CI crash to preserve existing test stability; bootstrap plumbing remains.
- Genuine IE activation/runtime: **BLOCKED/NOT TESTED**. No supported admin-free no-registry-write IE BHO discovery method. HKCU per-user registration requires registry writes and explicit authorization; no registration attempted. No genuine IE BHO load, SetSite, Advise, real BeforeNavigate2, genuine IE-originated authenticated IPC, or visible IE->CEF webpage rendering was verified.
- Security: no HKCU/HKLM writes, no ASR/Defender/UAC/policy bypass, no injection, no unauthenticated IPC fallback, no `--no-sandbox`.

Reports (phase75-ie-integration): `Development/Phase753D/reports/{CURRENT_BHO_AUDIT,GENUINE_IE_ACTIVATION_REPORT,BHO_COM_RUNTIME_REPORT,BEFORENAVIGATE2_RUNTIME_REPORT,AUTHENTICATED_IPC_IE_INTEGRATION,CEF_HOST_NAVIGATION_INTEGRATION,VISIBLE_RENDERING_VERIFICATION,STABILITY_AND_REGRESSION_REPORT,STANDARD_USER_DEPLOYMENT_REPORT,PHASE_7_5_3D_FINAL_REPORT}.md`

## 42. Phase 7.5.3E - Authorized BHO Registration & Genuine IE Activation (2026-12-24)

**Status: PARTIAL / BLOCKED (registration authorization + local execution policy)**

- Baselines preserved: 7.5.3A `7b69282`, 7.5.3B `d79521c`, 7.5.3C `836df3c`, 7.5.3D ledger `9ccfb3c`, Section 41 `af1bfac`. Phase 7.5.3E report commit: `e49f2c6` (phase75-ie-integration).
- Actual attempts: IE present x64/x86 (11.00.26100.9168); x64 `iexplore.exe -Embedding` process observed (PID 27228) then cleaned up; `about:blank` handoff/no persistent process observed. Read-only registry confirmed ReB0rn CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` not registered (HKCU/HKLM/WOW6432Node). Actual `CoCreateInstance` -> `0x80040154 REGDB_E_CLASSNOTREG`. CI artifacts inspected: `Phase75BhoSkeleton.dll` x64 (0x8664) and x86 (0x014C) export `DllGetClassObject/DllCanUnloadNow/DllMain`, no DllRegisterServer. In-process DPAPI protect/unprotect round-trip PASS. Local downloaded CI EXE execution blocked once (`Access is denied`); not retried.
- CI evidence (green): Phase75 https://github.com/Playerz-4/ie-reborn/actions/runs/51602007484, Phase75C https://github.com/Playerz-4/ie-reborn/actions/runs/51602007584 (x86+x64; controlled client IPC smoke, sandbox ON).
- Blocked: no explicit authorization for HKCU-only registration (registry write). Therefore genuine IE BHO load / SetSite / DWebBrowserEvents2 / BeforeNavigate2 / genuine IE-originated IPC / visible IE->CEF rendering NOT TESTED.
- Required next action (explicit authorization): HKCU-only per-user CLSID+InprocServer32(ThreadingModel=Apartment)+BHO key for named matching-bitness DLL path, with rollback and stop-on-ASR rule; no HKLM, no bypass.

Reports (phase75-ie-integration): `Development/Phase753E/reports/{BHO_REGISTRATION_ANALYSIS,REGISTRATION_AUTHORIZATION_REPORT,BHO_DLL_ARTIFACT_VERIFICATION,GENUINE_IE_PROCESS_VERIFICATION,BHO_COM_ACTIVATION_REPORT,BHO_MODULE_LOADING_REPORT,GENUINE_IE_NAVIGATION_EVENTS,IE_TO_CEF_IPC_INTEGRATION,VISIBLE_RENDERING_VERIFICATION,PHASE_7_5_3E_FINAL_REPORT}.md`; ledger preserved at `Development/Phase753D/reports/EXECUTION_FIRST_TEST_LEDGER.md`.

## 43. Phase 7.5.3F - GitHub-Hosted Genuine IE11 Runtime Testing (2026-12-24)

**Status: PARTIAL (environment audit PASS; registration-gated tests not authorized)**

- Preserved: 7.5.3A `7b69282`, 7.5.3B `d79521c`, 7.5.3C `836df3c`, 7.5.3D ledger `9ccfb3c`, 7.5.3E `e49f2c6`, Section 42 `fb5e3fd`. Phase 7.5.3F commits: `9ed1abf`, `4d174b8`, `6c0a235`.
- Actual read-only audit: https://github.com/Playerz-4/ie-reborn/actions/runs/51612429241 (windows-2022, SUCCESS). Windows Server 2022 Datacenter 10.0.20348 x64; `Internet-Explorer-Optional-amd64` Enabled; IE x64/x86 binaries present (11.00.20348.1).
- Genuine IE11 x64: normal and `-Embedding` launches produced running `iexplore.exe` processes (PIDs 6880/6512) with real path, no Edge handoff observed. x86 launch exited code 1 (inconclusive; needs dedicated 32-bit investigation).
- COM: `InternetExplorer.Application` CreateInstance succeeded (`System.__ComObject`). ReB0rn CLSID `CoCreateInstance` -> `0x80040154 REGDB_E_CLASSNOTREG` (expected unregistered).
- No registry writes performed. Genuine BHO load/SetSite/BeforeNavigate2/IE-originated IPC/visible rendering NOT TESTED.
- Next gate (explicit authorization required): temporary HKCU-only registration experiment on disposable windows-2022 runner only (CLSID+InprocServer32 Apartment+BHO key for matching x64 DLL, rollback, stop on ASR/Defender block). No local school machine changes. No HKLM.

Reports: `Development/Phase753F/reports/*` (phase75-ie-integration).

## 44. Phase 7.5.3G - BHO Registration & Genuine IE Discovery Experiment (2026-12-24)

**Status: PARTIAL — HKCU COM activation PASS; genuine IE BHO loading NOT observed (Outcome B)**

- Preserved: baselines through Section 43 `3e7ca9a`. Phase 7.5.3G commits: `e89222f`, `269f404`, `eb2b377`, `626d763`, `e4bdf52`.
- Authorization: user explicitly authorized temporary HKCU-only registration on disposable GitHub-hosted windows-2022 runner only. No school-laptop changes. No HKLM. Rollback verified.
- Dry-run (no writes): https://github.com/Playerz-4/ie-reborn/actions/runs/51619821921 SUCCESS — x64 `Phase75BhoSkeleton.dll` (SHA256 `E7280D52...CD5B`) verified; pre-reg CoCreateInstance = `0x80040154`.
- Authorized COM test: https://github.com/Playerz-4/ie-reborn/actions/runs/51620813607 SUCCESS — HKCU CLSID+InprocServer32(Apartment)+BHO key written (temporary), `CoCreateInstance`=S_OK, `IObjectWithSite` QI=S_OK, rollback confirmed.
- Authorized IE module-load test: https://github.com/Playerz-4/ie-reborn/actions/runs/51621688697 SUCCESS — InternetExplorer.Application navigated about:blank; x64 iexplore.exe (PID 3256) and x86 iexplore.exe (PID 6568) both showed `Phase75BhoSkeleton.dll` NOT loaded; rollback confirmed.
- Conclusion: per-user HKCU COM registration/activation works for the current BHO DLL on windows-2022, but genuine IE did not load the BHO under tested x64-native HKCU registration. SetSite/BeforeNavigate2/IE-originated IPC/visible rendering remain NOT TESTED.

Reports: `Development/Phase753G/reports/*` (phase75-ie-integration).

## 45. Phase 7.5.3G - HKLM BHO Registration Experiment (authorized disposable runner, 2026-12-24)

**Status: NEGATIVE for genuine IE load (Outcome B confirmed under HKLM) — COM activation PASS**

- Authorization (explicit): temporary HKLM registration experiment on disposable GitHub-hosted `windows-2022` runner only; no school-laptop modification; verify correct/complete x64 ReB0rn BHO DLL before registration; register only requested HKLM CLSID/InprocServer32 + BHO key; capture actual evidence; rollback+verify removal; no policy/Defender/ASR/UAC/sandbox bypass; no unrelated registry keys. All followed.
- Code/workflow commits (phase75-ie-integration): `8985e98` (BHO runtime log instrumentation + HKLM workflow), `1ac5dc0` (reports). Workflow dispatch copy on `main`: `487d2fa` (dispatch discovery only).
- Run (authorized): https://github.com/Playerz-4/ie-reborn/actions/runs/51633005165 (SUCCESS, windows-2022).
- Pre-registration DLL verification (PASS): `Phase75BhoSkeleton.dll` built from current source, SHA256 `FFAC6122F8297F36EFA97C0EF575DCDE29BFEE6C77631B247D4A88E9D85FC64C`, MACHINE `0x8664` (x64), exports `DllGetClassObject/DllCanUnloadNow/DllMain` present.
- Temporary HKLM registration (only requested keys): `HKLM\SOFTWARE\Classes\CLSID\{D7A4B8C1-6D31-4F2A-9E55-100000000001}` (`InprocServer32` = verified DLL path, `ThreadingModel=Apartment`) + `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{D7A4B8C1-6D31-4F2A-9E55-100000000001}`.
- COM activation after registration: `CoCreateInstance` = `0x00000000` (S_OK), `IObjectWithSite` QI = `0x00000000` (S_OK).
- Genuine IE11 test: `InternetExplorer.Application` COM object OK; navigated `about:blank` then `http://example.com`. x64 iexplore.exe PID 856 (modules 86->106) and x86 IEXPLORE.EXE PID 3740 (modules 78->101) both showed `Phase75BhoSkeleton.dll` **NOT loaded** before/after navigation. BHO instrumentation log `%TEMP%\ie_reborn_bho.log` missing (no SetSite/ConnectSink/BeforeNavigate2).
- Rollback verified: `ROLLBACK_DONE=1`, `CLSID_EXISTS=False`, `BHO_EXISTS=False`.
- Conclusion: COM activation works under HKLM for the verified x64 ReB0rn BHO DLL, but genuine IE11 did not load the BHO on windows-2022 under tested HKLM registration. Genuine IE BHO load/SetSite/DWebBrowserEvents2/BeforeNavigate2/IE-originated authenticated IPC/visible rendering remain NOT PROVEN. Per instruction, IPC-to-CEF-156 testing was not continued because genuine IE activation did not succeed.

Reports: `Development/Phase753G/reports/*` (phase75-ie-integration).

## 46. Phase 7.5.3I / 7.5.3I.1 - ATL BHO build + authorized HKCU genuine IE activation experiment (2026-12-25)

**Status: PARTIAL / NOT ACTIVATED (safe experiment executed; genuine IE BHO load not observed)**

- Preserved: Sections 1-45.
- Code: Phase 7.5.3I clean-room ATL BHO/DocObject scaffold pushed on `phase75-ie-integration` (`699c407`..`a3434de`; build fix `8522022`). BHO CLSID preserved `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`. ATL x64/x64 builds passed (run 51644852407 / 51643755144 evidence). Existing Phase75/75C builds remained green.
- Rollback safety fix (before experiment): `9b3345d` (`phase75-ie-integration`) hardened snapshot/rollback (`HkcuBhoExperiment.ps1` + 11 in-memory tests PASS; no registry writes).
- Authorized experiment (explicit user authorization, disposable windows-2022 only, HKCU x64 only): run https://github.com/Playerz-4/ie-reborn/actions/runs/51659273340 (SUCCESS, ref `phase75-ie-integration`). Workflow copy on `main` for dispatch discovery only: `f00663d`.
- Artifact: x64 `Phase75AtlIeIntegration.dll` SHA256 `8BBEEBF715C904AD7711074091C71F17DB9BE36845A3D71BDE6C2B3FE6E42F98`, machine 0x8664, exports OK.
- Registry: HKCU snapshot captured before write; temp HKCU CLSID+InprocServer32+ThreadingModel+BHO NoExplorer+PreApproved key applied; no HKLM/no Flags changes/no DocObject.
- COM activation (in-process): `CoCreateInstance` = `0x80040111` (CLASS_E_CLASSNOTAVAILABLE), no instance/QI.
- Genuine IE11 x64 test: IE COM object OK; navigated `about:blank` then `https://example.com`. x64 iexplore.exe PID 3808 and x86 IEXPLORE.EXE PID 7684 both `BHO_MODULE_LOADED=False` before/after navigation. BHO ATL log missing (no SetSite/ConnectSink/BeforeNavigate2).
- Rollback: `ROLLBACK_OK=1`; removed 4 created values/4 created keys; 0 errors; post-rollback state matched original snapshot.
- Conclusion: Genuine IE11 did not load the new ATL BHO; no SetSite/Advise/BeforeNavigate2 evidence. COM in-process activation also failed (0x80040111). IE->CEF rendering remains NOT PROVEN.

Reports: `Development/Phase753I1/reports/PHASE_7_5_3I_1_EXECUTION_REPORT.md` (phase75-ie-integration).

## 47. Phase 7.5.3I.2 - ATL class-factory root-cause diagnosis/fix (2026-12-25)

**Status: ROOT CAUSE IDENTIFIED/FIXED (registry-independent); genuine IE activation NOT rerun**

- Preserved: Sections 1-46.
- Root cause: `Development/Phase75/src/atl/AtlModule.cpp` used old ATL3 named object map (`BEGIN_OBJECT_MAP`/`OBJECT_ENTRY`/`END_OBJECT_MAP`) with `CAtlDllModuleT` (ATL7+). The named map was never wired to the module's auto object map, so `DllGetClassObject` returned `CLASS_E_CLASSNOTAVAILABLE` (0x80040111) for valid CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`. This matches 7.5.3I.1.
- Fix (minimal, source-only; CLSIDs/interfaces/IPC/sandbox unchanged): switched to `OBJECT_ENTRY_AUTO` for `RebornAtlBho` and `RebornDocObject` (`0b5b043`, build-fix `1a9a178`, `phase75-ie-integration`). No registry writes.
- Registry-independent diagnostic (disposable windows-2022, run https://github.com/Playerz-4/ie-reborn/actions/runs/51666437772, SUCCESS): fixed x64 DLL SHA256 `59BE6D26B145F41B8832B713A8E3193E2F95D7E62CA27573769E2F94D0F48E8E` (0x8664). Direct `LoadLibraryW` + `GetProcAddress(DllGetClassObject)` test: unknown CLSID => `0x80040111` (expected); requested BHO CLSID => `DllGetClassObject=0x00000000`, `CreateInstance(IUnknown)=0x00000000`, `QI(IObjectWithSite)=0x00000000`, cleanup OK.
- Not proven: genuine IE11 BHO load/SetSite/Advise/BeforeNavigate2/CEF rendering. No activation experiment rerun. Any new HKCU/HKLM registration or IE activation requires separate explicit user authorization.

Report: `Development/Phase753I2/reports/ATL_CLASS_FACTORY_DIAGNOSTIC_REPORT.md` (phase75-ie-integration).

## 48. Phase 7.5.3I.3 - Genuine IE11 BHO activation experiment (authorized, 2026-12-25)

**Status: BLOCKED (COM activation fixed; genuine IE BHO not loaded)**

- Preserved: Sections 1-47.
- Authorized scope executed (disposable GitHub Actions `windows-2022` only, HKCU x64 BHO CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` only, no HKLM/x86/DocObject/Flags/policy bypass, rollback+verification): run https://github.com/Playerz-4/ie-reborn/actions/runs/51668100443 (SUCCESS), ref `phase75-ie-integration` @ `7f5dbd8`.
- Corrected x64 DLL (built from fixed source): `Phase75AtlIeIntegration.dll` SHA256 `EBCF31E2F8AE69D15CFCBF73B3CDB0411144B7FBE2FCDCEFECF42BC9FEAD78E2` (0x8664), exports OK.
- Registry: pre-write snapshot captured; approved HKCU temp registration applied (CLSID/InprocServer32/ThreadingModel/BHO NoExplorer=1/PreApproved key-only); no pre-existing values changed.
- COM activation: `CoCreateInstance=0x00000000` (S_OK), `QI(IObjectWithSite)=0x00000000` (S_OK) — class factory fixed/functional.
- Genuine IE11: `InternetExplorer.Application` launched; navigated `about:blank` then `https://example.com`. x64 iexplore.exe PID 4500 and x86 IEXPLORE.EXE PID 4572 both `BHO_MODULE_LOADED=False` before/after. BHO ATL log missing. No SetSite/Advise/BeforeNavigate2 evidence.
- Rollback: `registry_rollback.json` Ok=true, removed 4 created values/4 created keys, 0 errors; post-rollback snapshot verification passed (workflow success).
- Conclusion: genuine IE11 did not load the corrected BHO despite S_OK COM activation; IE->ReB0rn interception/IPC/CEF rendering remains NOT PROVEN. Further diagnosis needed (policy/add-on state/IE process model) without security bypass.

Report: `Development/Phase753I3/reports/GENUINE_IE_BHO_ACTIVATION_REPORT.md` (phase75-ie-integration).

## 49. Phase 7.5.3I.4 - Read-only IE BHO discovery diagnostic (2026-12-25)

**Status: READ-ONLY DIAGNOSTIC COMPLETE (no new activation; cause still not definitive)**

- Preserved: Sections 1-48.
- Read-only runs on disposable windows-2022 (no registry writes/registration/activation/policy changes): 51795950631 (baseline), 51796492118 (deep policy read).
- Evidence: IE11 x64+x86 present (11.00.20348.1). Runner baseline has no HKCU Browser Helper Objects key; HKLM BHO keys (64-bit + WOW6432Node) contain only 2 preinstalled Microsoft CLSIDs (`{1FD49718-1D00-4B19-AF5F-070AF6D5D54C}`, `{3a32fd34-86aa-4d17-9d15-ee069d53f9dc}`).
- Policy: `Enable Browser Extensions`=yes (HKCU); no NoExtensions/Restrictions keys seen. `HKLM\...\Policies\Ext\CLSID` lists only `{1FD49718-1D00-4B19-AF5F-070AF6D5D54C}=1`; `Policies\Ext` values empty (RestrictToList not present/captured). Ext\Settings keys absent.
- Correlation with 7.5.3I.3 (51668100443): corrected DLL COM activation/IObjectWithSite S_OK, but genuine IE (x64 PID 4500 / x86 PID 4572) showed BHO_MODULE_LOADED=False and no ATL log/SetSite/Advise/BeforeNavigate2.
- Assessment (not definitive): most consistent with IE never discovering/accepting the HKCU-registered test BHO in this runner environment (discovery/policy/environment), not COM class-factory registration failure. Not proven: HKCU BHO impossible, policy-allowlist enforcement as sole blocker, or DLL-load attempt failure.
- Recommended next read-only step: capture Policies\Ext RestrictToList/ListBox_Support_CLSID and compare preinstalled HKLM BHO CLSID/InprocServer32/category registrations. Any HKLM registration/activation experiment would require separate explicit authorization.

Report: `Development/Phase753I4/reports/IE_BHO_DISCOVERY_DIAGNOSTIC_REPORT.md` (phase75-ie-integration).

## 50. Phase 7.5.3I.5 - Known-good BHO registration comparison (2026-12-25)

**Status: READ-ONLY COMPARISON COMPLETE (no new activation)**

- Preserved: Sections 1-49.
- Read-only run 51803170256 (disposable windows-2022) compared two preinstalled HKLM BHOs with ReB0rn's 7.5.3I.3 HKCU registration.
- Known-good BHOs (both HKLM 64-bit + WOW6432Node, both have InprocServer32+ThreadingModel=Apartment):
  - `{1FD49718-1D00-4B19-AF5F-070AF6D5D54C}` IEToEdge BHO: ProgID/TypeLib/Programmable/VersionIndependentProgID; Implemented Category `{59FB2056-D625-48D0-A944-1A85B5AB2640}` present; BHO discovery NoExplorer="1" (String); HKLM PreApproved present.
  - `{3a32fd34-86aa-4d17-9d15-ee069d53f9dc}` Web Test Recorder 17.0: ProgID/TypeLib/Version/VersionIndependentProgID; no Implemented Categories; no PreApproved; BHO discovery NoExplorer=1 (DWORD).
- Policy: `Policies\Ext\CLSID` lists only `{1FD49718...}=1` (64-bit + WOW6432Node); `RestrictToList`/`ListBox_Support_CLSID`/`IgnoreFrameApprovalCheck` absent. Web Test Recorder is registered as BHO but not listed in Ext\CLSID policy.
- ReB0rn 7.5.3I.3 delta: HKCU-only (no HKCU BHO container existed on runner), x64-only, no ProgID/TypeLib/categories; COM activation/IObjectWithSite S_OK but IE never loaded DLL.
- Most likely explanation (medium confidence): HKCU-only/x64-only registration mismatched runner/docs baseline (HKLM + dual-arch BHO discovery). Not definitive; policy/EPM/bitness not ruled out. Corrected ATL DLL + HKLM dual-arch registration remains untested and would require separate explicit authorization.

Report: `Development/Phase753I5/reports/KNOWN_GOOD_BHO_REGISTRATION_COMPARISON.md` (phase75-ie-integration).

## 51. Phase 7.5.3I.6 - HKLM dual-arch BHO activation experiment preparation (2026-12-25)

**Status: PREPARATION COMPLETE (NOT EXECUTED; no registry writes)**

- Preserved: Sections 1-50.
- Corrected ATL source verified (OBJECT_ENTRY_AUTO, BHO CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`, DocObject out of scope). Read-only CI build 51814779273 (SUCCESS, phase75-ie-integration): x64 SHA256 `8B2A75F0DE4F3228EB2246DEC0833DDEFE23BCA29415D1C2B87C23DBEF78B727` (0x8664), x86 SHA256 `AE23685816B9CA6B3EC9FDE52BC010317CADC65F96AE9AB9250076F9357A8E1A` (0x014C).
- Proposed temp HKLM dual-arch plan (target CLSID only): HKLM 64-bit + WOW6432Node CLSID\InprocServer32(default+ThreadingModel=Apartment) + Browser Helper Objects\{CLSID}\NoExplorer=1; no PreApproved/Flags/policies/Ext/PM-EPM/HKCU; preserve existing MS BHOs.
- Safety infra: `Development/Phase753I6/scripts/HklmBhoExperiment.ps1` (scope guard, snapshot, apply, rollback, post-rollback compare) + in-memory tests 8/8 PASS.
- Workflow prepared (read-only default, exact auth `YES_AUTHORIZE_PHASE753I6_HKLM_DUAL_ARCH`, not dispatched): `.github/workflows/test-phase753i6-hklm-dualarch-bho.yml`.
- Remaining risks: HKCU/allow-list/EPM/bitness ambiguity; HKLM corrected-DLL path untested. Any HKLM registration/activation requires separate explicit authorization.

Report: `Development/Phase753I6/reports/HKLM_DUAL_ARCH_EXPERIMENT_PREPARATION.md` (phase75-ie-integration).

## 52. Phase 7.5.3I.6 - HKLM dual-arch BHO activation experiment (authorized, 2026-12-26)

**Status: BLOCKED (HKLM dual-arch + COM activation succeeded; genuine IE BHO not loaded)**

- Preserved: Sections 1-51.
- Authorized scope executed (disposable windows-2022 only; HKLM 64-bit + WOW6432Node BHO CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` only; no HKCU/DocObject/PreApproved/Flags/policy/PM-EPM/Defender/ASR/UAC/local-laptop changes): run https://github.com/Playerz-4/ie-reborn/actions/runs/51833274738 (SUCCESS), ref `phase75-ie-integration` @ `20490cb`.
- DLLs (built/verified): x64 SHA256 `1F3CFB4A443A85B1D15EEC6C29C7C2A8F77F6B07D7D8D35243F3537E287C38F8` (0x8664), x86 SHA256 `F7BAC45721945BFB11E117FAF27E979E7073660CE31754014D17D51DFB1E9810` (0x014C), exports OK.
- Registration: pre-write snapshot captured; HKLM 64-bit + WOW6432Node CLSID/InprocServer32/ThreadingModel + BHO discovery/NoExplorer=1 applied (6 keys/8 values created, 0 pre-existing changed). No PreApproved/Flags/policies.
- COM activation: x64 `CoCreateInstance=0x00000000`, `QI(IObjectWithSite)=0x00000000`.
- Genuine IE11: `InternetExplorer.Application` navigated about:blank + https://example.com. x64 iexplore.exe PID 832 and x86 IEXPLORE.EXE PID 5288 both `BHO_MODULE_LOADED=False` before/after; BHO ATL log missing. No SetSite/Advise/BeforeNavigate2.
- Rollback: Ok=true, removed 8 values/6 keys, 0 errors; post-rollback snapshot verification passed.
- Conclusion: HKLM+dual-arch registration was not sufficient. IE->ReB0rn interception/IPC/CEF rendering remains NOT PROVEN. Likely remaining causes are runner/IE add-on policy or process-model restrictions (unproven), not class-factory/COM registration.

Report: `Development/Phase753I6/reports/HKLM_DUAL_ARCH_ACTIVATION_REPORT.md` (phase75-ie-integration).

## 53. Phase 7.5.3I.7 - BHO discovery root-cause investigation (2026-12-26)

**Status: PARTIAL / BLOCKED (evidence-based diagnosis; no definitive single root cause)**

- Preserved: Sections 1-52.
- Scope (read-only): audited I.3 (51668100443) / I.6 (51833274738) evidence, process-model instrumentation, BHO implementation, known-good I.5 comparison, and MS docs. No registry writes, no registration/activation experiments, no policy/security changes.

### Findings
- **Ruled out as sole cause:** ATL object-map/class-factory defect (fixed 7.5.3I.2; CoCreateInstance+QI IObjectWithSite S_OK), HKCU-only registration (I.3), x64-only registration (I.6 used HKLM 64-bit + WOW6432Node, both DLLs).
- **Process-model audit:** I.6 enumerated all iexplore processes pre/post navigation (x64+WOW64 seen) and checked module names; no module-enum errors reported. Gaps: no parent/command-line/integrity/EPM context, no DllMain/GetClassObject logging, no loader/ETW trace, automation launch context. Module snapshots showed DLL absent but cannot distinguish "never discovered" vs "rejected before load" vs "load/init failure before log".
- **BHO audit:** COM map/IObjectWithSite/SetSite/sink logic reasonable; no DllMain/GetClassObject diagnostics existed (added in this phase). No ProgID/TypeLib/category/PreApproved, but known-good Web Test Recorder also lacked categories/PreApproved.
- **Discovery/policy:** MS docs specify HKLM BHO discovery + in-proc COM + IObjectWithSite. Runner has only HKLM MS BHOs (dual-arch). Policies\Ext\CLSID allow-lists only IEToEdge BHO; RestrictToList/ListBox_Support_CLSID absent (ambiguous). Web Test Recorder registered but not in Ext\CLSID list.
- **Most plausible (unproven):** WS2022/IE11 environment policy or loading restriction prevents third-party BHO load despite correct HKLM dual-arch registration; alternatively load attempt fails before observable trace.

### Admin-free architecture decision
- No supported/admin-free genuine-IE BHO discovery path evidenced (HKLM is documented; HKCU not proven). Reg-free COM unproven for BHO discovery enumeration.
- If admin-free is mandatory, prefer per-user standalone IE Reborn host architecture (not genuine IE frame); do not claim IE BHO/CEF-inside-IE integration.

### Code/diagnostics (non-invasive)
- Added DllMain(PROCESS_ATTACH/DETACH) + DllGetClassObject logging to `Development/Phase75/src/atl/AtlModule.cpp` (no registry/policy behavior change).

Reports: `Development/Phase753I7/reports/BHO_DISCOVERY_ROOT_CAUSE_REPORT.md`, `Development/Phase753I7/reports/ADMIN_FREE_INTEGRATION_ARCHITECTURE.md` (phase75-ie-integration).

## 54. Phase 7.5.3I.8 - Instrumented BHO loading investigation (authorized disposable experiment, 2026-12-26)

**Status: PARTIAL / BLOCKED (no BHO load/DllMain/DllGetClassObject observed; ETW image-load trace unavailable; rollback verified)**

- Preserved: Sections 1-53.
- Explicit authorization: `YES_AUTHORIZE_PHASE753I8_DISPOSABLE_BHO_DIAGNOSTICS` (separate from I.6). Disposable `windows-2022` only. No HKCU/DocObject/PreApproved/Flags/policy/PM-EPM/Defender/ASR/UAC/local-machine changes.
- Workflow repaired (was 3-byte BOM/missing on main): `test-phase753i8-bho-loader-diagnostics.yml` on main `8c41c3a`, feature `7182ecb`. Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51919023653 (diagnostic step failed after evidence collection; rollback+upload succeeded).
- Instrumented DLLs (run-built): x64 SHA256 `1F3AE0FD9C2892F7C022944C5EC57749D65438976F61F04AFE6DE5D07A00A2E6` (0x8664), x86 `AC0239DD5E1AFF628571EF0F88942149492C961DA635AF92B3543EDEFF6DA413` (0x014C). Source instrumentation: DllMain/DllGetClassObject Win32 fixed-buffer logging (`24569be`).
- Registration (I.6 scope, target CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` only): snapshot captured; 6 keys/8 values created, 0 pre-existing changed. Rollback `always()` OK=true, removed 8 values/6 keys, 0 errors, post-rollback snapshot verification passed.
- Genuine IE (COM-launched): x64 frame `iexplore.exe` PID 4952 (ppid 996, `-Embedding`) + x86 tab `IEXPLORE.EXE` PID 4856 (ppid 4952, `SCODEF`/`CREDAT`) observed. Navigated about:blank, local loopback (served YES, port 49215), https://example.com.
- Evidence: `BHO_MODULE_LOADED=False` for both processes at all snapshots (before/after launch/about:blank/loopback/example.com/quit); module counts changed but no Phase75AtlIeIntegration loaded. `%TEMP%\ie_reborn_bho_atl.log` **MISSING** (no DllMain/GetClassObject/SetSite/Advise/BeforeNavigate2). ETW kernel image-load trace not captured (`logman` "Element not found" / no ETL) — instrumentation limitation.
- Conclusion (Outcome A, not definitive): no observed DLL load/activation in enumerated IE processes. Strengthens I.7; does not prove "never attempted" vs "rejected before DllMain/trace". CEF-inside-genuine-IE / IE-originated authenticated IPC remain NOT PROVEN.
- Architecture decision unchanged: no admin-free genuine-IE BHO discovery/loading path demonstrated; per-user standalone IE Reborn host remains realistic if admin-free mandatory.

Reports/artifacts: `Development/Phase753I8/reports/INSTRUMENTED_BHO_LOADING_REPORT.md`, `Development/Phase753I8/reports/IE_INTEGRATION_ARCHITECTURE_UPDATE.md` (`phase75-ie-integration`).

## 55. Phase 7.5.3I.9 - Definitive BHO discovery/loading root-cause investigation (read-only, 2026-12-26)

**Status: INCONCLUSIVE (evidence-strengthened). Root cause not definitively proven.**

- Preserved: Sections 1-54 unchanged.
- Scope: read-only repo/artifact/report/source/workflow inspection. No registry writes, no registration/activation experiments, no policy/PM-EPM/Defender/ASR/UAC/security changes, no local machine changes.

### Verified evidence
- I.3 (HKCU x64, 51668100443): COM `CoCreateInstance` + `QI(IObjectWithSite)` S_OK; genuine IE x64+x86 no module/log/callbacks; rollback OK.
- I.6 (HKLM 64+WOW6432, 51833274738): same COM S_OK; genuine IE no module/log/callbacks; rollback OK.
- I.8 (instrumented, HKLM 64+WOW6432, 51919023653): x64 frame PID 4952 + x86 tab PID 4856 navigated about:blank/loopback/example.com; `Phase75AtlIeIntegration` module not loaded in any snapshot; `%TEMP%\ie_reborn_bho_atl.log` missing (no DllMain/GetClassObject/SetSite/Advise/BeforeNavigate2). ETW image-load trace not captured (`logman start` "Element not found"; no ETL). Rollback verified (8 values/6 keys removed, 0 errors).

### Investigation findings
- ATL/COM: `OBJECT_ENTRY_AUTO` present for BHO+DocObject; correct exports/def; IObjectWithSite/SetSite/sink implementation present. Standalone COM activation proven S_OK.
- Registration/arch: I.6/I.8 used HKLM 64-bit + WOW6432Node CLSID/InprocServer32/ThreadingModel + BHO discovery key (target CLSID only). Matches documented HKLM discovery and MS dual-arch samples.
- Known-good comparison (I.5): MS BHOs dual-arch HKLM; Web Test Recorder lacks category/PreApproved and is not in Policies\Ext\CLSID (so category/PreApproved/listing not consistently required).
- ETW diagnostic gap: I.8 used `Microsoft-Windows-Kernel-Image` provider name (logman "Element not found"). Likely fix: `Microsoft-Windows-Kernel-Process` keyword 0x40 (image load). Workflow prep-fixed in I.9 (no run).

### Root-cause classification
- **H. Inconclusive (bounded).** Most supported: **A. discovery/gating failure before DLL load** (low/medium confidence). Not ruled out: **E. load/init failure before DllMain** (low, no evidence). Ruled out as sole cause: C (arch/views), D after load, F after object creation.
- High confidence: DLL was not loaded in observed IE processes. Low confidence: exact gate reason.

### Architecture recommendation
- BHO problem NOT fixed. No CEF-inside-genuine-IE / IE-originated authenticated IPC demonstrated.
- Admin-free genuine-IE BHO path remains unproven/unsupported (HKLM admin-requiring; HKCU unproven). Per-user standalone IE Reborn host remains the realistic admin-free product shape.

### Next step (NOT EXECUTED — AWAITING AUTHORIZATION)
- Separately authorized disposable-runner rerun with fixed ETW (`Kernel-Process` image-load) + same I.6-scope HKLM temp registration/rollback to obtain loader-level evidence.

Reports: `Development/Phase753I9/reports/BHO_ROOT_CAUSE_INVESTIGATION.md`, `Development/Phase753I9/reports/I9_EVIDENCE_INDEX.md` (`phase75-ie-integration`).

## 56. Phase 7.5.3I.9 Diagnostic Rerun - Corrected ETW image-load evidence (authorized disposable run, 2026-12-26)

**Status: Outcome E (no ReB0rn DLL image-load event observed). BHO not fixed.**

- Preserved: Sections 1-55 unchanged.
- Authorization (exact): `YES_AUTHORIZE_PHASE753I9_ETW_DIAGNOSTIC_RERUN_DISPOSABLE_HKLM_DUAL_ARCH`. Scope respected: disposable `windows-2022` only; HKLM 64+WOW6432 temp registration for target CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` only (I.6 scope); no HKCU/DocObject/PreApproved/Flags/policies/PM-EPM/Defender/ASR/UAC/security changes.

### Run / builds
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51923834046 (SUCCESS; rollback/upload succeeded). Workflow `test-phase753i9-etw-bho-loader-diagnostics.yml` (`phase75-ie-integration` `0e5f0e7`, main copy `61da427`).
- Instrumented DLLs (built from source): x64 SHA256 `E5FB0092611832266C8EF3DBDC667253BF7D8BDE2E77A46B4A97774BBA9D04FC` (0x8664), x86 `24022D91D998620423A1E3067A7F206BB604F270655D3C4BA053C918693F71D2` (0x014C), exports OK.

### ETW
- Provider: `Microsoft-Windows-Kernel-Process` (`{22FB2CD6-0E7B-422B-A0C7-2FAD1FD0E716}`), keyword `0x40` (WINEVENT_KEYWORD_IMAGE), level `0x4`. Start RC=0, stop RC=0.
- ETL: 131072 bytes, decoded by tracerpt. Summary: 382 ImageLoad + 73 ImageUnload, 0 lost.

### Genuine IE / navigation
- x64 frame PID 3716 (`iexplore.exe -Embedding`, ppid 992) + x86 tab PID 5668 (`IEXPLORE.EXE` SCODEF:3716 CREDAT, ppid 3716).
- Navigated `about:blank`, local loopback `http://127.0.0.1:54972/` (served YES), `https://example.com`.

### Result (Outcome E)
- Image-load events for IE PIDs: 3716=142, 5668=163 (normal modules visible incl. iexplore.exe/ntdll.dll/ExplorerFrame.dll). **`Phase75AtlIeIntegration` / `ie_reborn` matches in trace: 0.**
- Module snapshots: BHO not loaded in either process at any snapshot. ATL log missing (no DllMain/GetClassObject/SetSite/Advise/BeforeNavigate2).
- Proves: DLL not loaded in observed IE processes during traced window. Does not prove why (discovery/gating vs other pre-load rejection).

### Rollback
- Snapshot before apply; 6 keys/8 values created, 0 pre-existing changed. Rollback Ok=true, removed 8 values/6 keys, 0 errors; post-rollback comparison passed. Registry restored.

### Next
- Root cause still unresolved (loader-level non-load now evidenced). I.10 not started. No security/policy/sandbox weakening.

Reports/evidence: `Development/Phase753I9/reports/ETW_DIAGNOSTIC_RERUN_REPORT.md`, `Development/Phase753I9/reports/ETW_EVIDENCE_INDEX.md`, `Development/Phase753I9/Rerun/*` (`phase75-ie-integration`).

## 57. Phase 7.5.3I.9.1 - BHO pre-load discovery/enumeration/eligibility investigation (read-only, 2026-12-26)

**Status: INCONCLUSIVE (leading documented candidate identified). No repair. I.10 not started.**

- Preserved: Sections 1-56 unchanged. Read-only investigation only (no registry writes, no registration/activation experiments, no policy/security changes).

### Evidence base (verified)
- I.9 rerun (51923834046, Section 56): ETW image-load trace verified/captured/decoded (Kernel-Process 0x40, RC=0, 382 loads/73 unloads, 0 lost). x64 frame PID 3716 and x86 tab PID 5668 showed 142/163 image-load events with normal modules visible; **0** `Phase75AtlIeIntegration`/`ie_reborn` matches. No module, no ATL log, no DllMain/GetClassObject/SetSite/Advise/BeforeNavigate2. Rollback verified.
- Registration (I.9): HKLM 64+WOW6432 CLSID/InprocServer32/Apartment + BHO key for `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` only; matched core documented BHO discovery pattern.

### Findings
- **Global eligibility (I.4 baseline):** `Enable Browser Extensions=yes`; no NoExtensions/IE Restrictions observed. `RestrictToList`/`ListBox_Support_CLSID` absent; Policies\Ext\CLSID listed only IEToEdge CLSID. Not complete proof.
- **Per-add-on/policy:** target CLSID not pre-existing; no RestrictToList evidence. Web Test Recorder registered but not listed in Policies\Ext\CLSID (weakens "not listed => blocked").
- **Registration comparison:** ReB0rn lacks ProgID/TypeLib/VersionIndependentProgID and lacks `CATID_AppContainerCompatible` `{59fb2056-d625-48d0-a944-1a85b5ab2640}` (IEToEdge has it; Web Test Recorder does not). DLL path was workspace build dir (not Program Files/AppContainer-readable location).
- **EPM/AppContainer (leading candidate):** MS docs state incompatible BHOs are not loaded when EPM/AppContainer active; IE checks AppContainer-compatible registration/category. Consistent with "no image load/no DllMain". **Not confirmed** (missing runner EPM/Isolation/TabProcGrowth/Zone 2500, process integrity/AppContainer, DLL ACL evidence).

### Root-cause classification
- **F. Inconclusive.** Leading candidate: **B/E (EPM/AppContainer eligibility/compatibility restriction)**, medium plausibility / low confirmation. Rules out: DLL loaded, COM activation failure after load, BHO init after SetSite.

### Architecture feasibility
- Admin-free + genuine-IE BHO remains unsupported/unproven (HKLM admin-required; HKCU not evidenced; EPM-compatible install/registration constraints). Standalone per-user IE Reborn host is realistic admin-free product shape (not CEF-inside-genuine-IE).

Reports/scripts: `Development/Phase753I91/reports/BHO_PRELOAD_ELIGIBILITY_INVESTIGATION.md`, `Development/Phase753I91/reports/I91_EVIDENCE_INDEX.md`, `Development/Phase753I91/scripts/AnalyzeI9RerunEvidence.ps1` (`phase75-ie-integration`).

## 58. Phase 7.5.3I.9.2 - HKCU per-user BHO discovery & EPM compatibility feasibility (read-only, 2026-12-26)

**Status: B. Partial HKCU support only (read-only investigation). No repair. I.10 not started.**

- Preserved: Sections 1-57 unchanged. No registry writes/experiments/security changes.

### Key evidence
- **I.3 (HKCU x64, 51668100443):** registered HKCU COM CLSID/InprocServer32 (x64) + HKCU BHO discovery key + HKCU PreApproved for `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`. COM `CoCreateInstance` S_OK, `QI(IObjectWithSite)` S_OK. Genuine IE x64 frame+x86 tab observed; `BHO_MODULE_LOADED=False`; no ATL log/callbacks. Rollback verified. **Not tested:** WOW6432Node/32-bit HKCU, HKLM discovery + HKCU COM split, EPM/AppContainer-compatible registration/path.
- **I.6/I.9 (HKLM dual-arch):** correct HKLM 64+WOW6432 registration; no IE load.

### Findings
- **COM registration in HKCU:** Confirmed possible (Windows HKCR merges HKCU\Software\Classes; I.3 S_OK).
- **IE BHO discovery in HKCU:** No Microsoft-documented support found. MS BHO docs/AskPerf specify HKLM `...\Explorer\Browser Helper Objects` only. osquery checks HKCU for inventory (not IE behavior proof). I.3 HKCU BHO discovery key gave no IE load.
- **EPM/AppContainer:** independent unresolved blocker (I.9.1); ReB0rn lacks CATID_AppContainerCompatible; DLL not in AppContainer-readable location.
- **Admin-free + genuine IE BHO:** not supported by available evidence (HKLM discovery documented/admin-required; HKCU discovery undocumented/negative).

### Classification
- **B. Partial HKCU support only** — COM can be per-user; BHO discovery remains machine-wide (HKLM) per docs/evidence.

### Matrix (summary)
- COM activation: Confirmed (HKCU). BHO discovery: Unsupported by docs / Observed negative (HKCU). Genuine IE load: Unverified/negative. Admin-free discovery: Unsupported.

Reports/scripts: `Development/Phase753I92/reports/HKCU_BHO_DISCOVERY_FEASIBILITY.md`, `Development/Phase753I92/reports/I92_EVIDENCE_INDEX.md`, `Development/Phase753I92/scripts/AnalyzeHkcuFeasibility.ps1` (`phase75-ie-integration`).

## 59. Phase 7.5.3I.9.3 - Admin-free genuine IE integration alternatives (read-only, 2026-12-26)

**Status: READ-ONLY INVESTIGATION COMPLETE. No repair/registration/experiment. I.10 not started.**

- Preserved: Sections 1-58 unchanged. No registry writes, no security changes, no workflow dispatch.

### Baseline (from I.3/I.6/I.8/I.9/I.9.1/I.9.2)
- In-process BHO: HKCU COM registration works (I.3 S_OK) but HKCU BHO discovery not MS-documented and negative in I.3; HKLM dual-arch BHO registered but still no DLL image load in genuine IE (I.9 ETW Outcome E). I.9.2 classification B (partial HKCU support only). EPM/AppContainer remains unconfirmed leading in-process blocker candidate.

### Alternatives evaluated
- **Explorer Bar/Desk/Tool band:** genuine IE in-process COM objects; can access IWebBrowser2 and sink DWebBrowserEvents2 when loaded. But COM/category registration is machine-oriented (HKLM/HKCR/component category); HKCU Explorer Bars key is settings/cache only. Visible UI; EPM/in-process constraints remain. **Not proven admin-free.**
- **HKCU IE Extensions / MenuExt:** per-user, admin-free, genuine IE UI commands; click-triggered only. **No persistent navigation-event integration**; not BHO replacement.
- **URLSearchHook:** only for unresolved protocol/address translation. **No normal HTTP/HTTPS nav events.** Not suitable.
- **External COM automation (IShellWindows + IWebBrowser2 + DWebBrowserEvents2):** per-user process, **no registration/admin required**, attaches to real running `iexplore.exe` via documented COM. Can enumerate windows and subscribe to documented navigation events. **Not a BHO**. Runtime delivery/timing/EPM access/cancel-latency unproven in this project.

### Comparison (summary)
| Mechanism | Admin-free | In-process | Nav events | EPM risk | Verdict |
|---|---|---|---|---|---|
| Traditional BHO | No (HKLM discovery) | Yes | Yes when loaded | High/unknown | Blocked |
| Explorer Bar | Unverified/likely no | Yes | Yes when shown | High/unknown | Not admin-free proven |
| Extensions/MenuExt | Yes | No | No | N/A | Launcher only |
| URLSearchHook | N/A | Yes | No (unresolved only) | N/A | Unsuitable |
| External COM automation | Yes | No | Documented (runtime-unproven) | Lower than in-proc, unverified | **Best candidate** |

### Recommendation
- **Best candidate:** **B/C** — external per-user ReB0rn IE Integration Agent using `IShellWindows`/`IWebBrowser2`/`DWebBrowserEvents2` + existing authenticated IPC + NavigationRouter + CEF host. Optional HKCU Extensions button for launcher only.
- **Must not claim:** not a BHO; not "CEF inside genuine IE" until real IE-originated event -> router -> IPC -> CEF rendering is proven.
- **Next step (not executed):** separately authorized disposable-runner runtime smoke (Plan X1, no registry writes) to prove external agent receives real BeforeNavigate2 from genuine IE.

Reports/scripts: `Development/Phase753I93/reports/ADMIN_FREE_IE_INTEGRATION_ALTERNATIVES.md`, `Development/Phase753I93/reports/I93_EVIDENCE_INDEX.md`, `Development/Phase753I93/scripts/AnalyzeI93Evidence.ps1` (`phase75-ie-integration`).

## 60. Phase 7.5.3I.9.4 - External IE COM automation runtime verification (X1) (Stage 1 preparation, 2026-12-26)

**Status: STAGE 1 PREPARATION COMPLETE. Runtime X1 NOT EXECUTED (no explicit authorization).**

- Preserved: Sections 1-59 unchanged. No registry writes, no security changes, no workflow dispatch, no runtime test.

### Authorization
- Required exact separate authorization: `YES_AUTHORIZE_PHASE753I94_EXTERNAL_IE_COM_AUTOMATION_X1_DISPOSABLE`.
- Not received (instruction text does not count). Runtime stopped after Stage 1.

### Prepared prototype (not runtime-proven)
- New separate per-user component: `Development/Phase753I94/src/IntegrationAgent` (ReB0rnIeIntegrationAgent). Uses documented COM automation only: `CLSID_ShellWindows`/`IShellWindows` -> `IWebBrowser2` -> `IConnectionPointContainer`/`DIID_DWebBrowserEvents2` -> `IDispatch` sink.
- Observes BeforeNavigate2/NavigateComplete2/DocumentComplete/NewWindow3/NavigateError/OnQuit; logs HWND/PID/exe/arch/object identity/URL/frame/flags/timestamp/sequence. No cancel/redirect/content capture.
- No BHO registration, no HKLM/HKCU writes, no injection/hooks, no service/driver, no security changes.
- Workflow template prepared (`workflow_dispatch` only) with exact auth gate; runtime job blocked unless authorized. No dispatch.

### Validation
- `Development/Phase753I94/scripts/Stage1Validation.ps1`: PASS.
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS.
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS.

### Outcome
- **Outcome E — Inconclusive (runtime not authorized/executed).** All runtime acceptance criteria remain unproven.
- Next (only after explicit authorization + X1 success): Phase 7.5.3I.9.5 connect agent -> authenticated IPC -> Navigation Router -> CEF 156 (no automatic start).

Reports: `Development/Phase753I94/reports/EXTERNAL_IE_COM_AUTOMATION_RUNTIME_REPORT.md`, `Development/Phase753I94/reports/I94_EVIDENCE_INDEX.md` (`phase75-ie-integration`).

## 61. Phase 7.5.3I.9.4 - X1 runtime result (authorized, 2026-12-26)

**Status: X1 EXECUTED (disposable windows-2022). Outcome E — Inconclusive. No IE navigation event delivery proven.**

- Preserved: Sections 1-60 unchanged. No registry writes, no BHO registration, no injection/hooks, no security-setting changes.
- Authorization: separate user message `YES_AUTHORIZE_PHASE753I94_EXTERNAL_IE_COM_AUTOMATION_X1_DISPOSABLE`.
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51939448510 (ref `phase75-ie-integration`, commit `59dda23`).

### Results
- Build: PASS (x64 SHA256 `2DC55B80CC5B0A2E950C0C255157631BBB1A5329B68F972C185820991ED439D4`, x86 `66479D2028DB8D843CE086A1309D77214529558A6CACD908CDABA5BC98ABD95B`).
- Genuine IE observed: x64 frame PID 6524 `iexplore.exe`, x86 tabs PIDs 7956/3768. PowerShell `Shell.Application.Windows()` saw 2 IE windows.
- ReB0rn agent (x64, started before IE): log contains only START + one `ENUM_SCAN shell_window_count=0`; no later scans, no ATTACH, no DWebBrowserEvents2 subscription, no BeforeNavigate2/NavigateComplete2/DocumentComplete/OnQuit. Silent early stop/crash suspected (cause not established).
- Standard-user verification: **NOT proven** (`runnervm4wwbs\runneradmin`, admin=True, High Mandatory Level).
- EPM/security: read-only settings captured; no changes made.

### Classification
- **Outcome E — Inconclusive.** No acceptance criterion for real external-agent event delivery met. Useful partial evidence: builds OK, genuine IE visible to ShellWindows COM from PowerShell; agent prototype needs debug/fix before claiming integration.

Reports/evidence: `Development/Phase753I94/reports/EXTERNAL_IE_COM_AUTOMATION_RUNTIME_REPORT.md`, `Development/Phase753I94/reports/I94_EVIDENCE_INDEX.md`, `Development/Phase753I94/Rerun/51939448510/*` (`phase75-ie-integration`).

## 62. Phase 7.5.3I.9.4.1 - External IE agent discovery/lifecycle fix (Stage 1, 2026-12-26)

**Status: STAGE 1 COMPLETE. Debug rerun NOT EXECUTED (no explicit authorization).**

- Preserved: Sections 1-61 unchanged. No registry/security/account changes. No workflow dispatch.

### Failure cause (from X1 run 51939448510)
- Agent logged `START` + one `ENUM_SCAN shell_window_count=0` only; no subsequent scans/attach/events/exit. IE was present (ShellWindows saw 2 IE windows). Agent stayed alive until workflow killed it.
- **Exact defect:** timer ID mismatch in `Development/Phase753I94/src/IntegrationAgent/main.cpp`. `SetTimer(nullptr, 1, 1000, nullptr)` returns a real timer ID when `hwnd==NULL`, but handler checked `msg.wParam == 1`; WM_TIMER ticks were ignored, so periodic scans never ran. Not an IShellWindows incompatibility.

### Fixes (Stage 1)
- Fixed timer dispatch (`msg.wParam == timer`, `hwnd==nullptr`).
- Added structured millisecond/PID/TID/arch logging, explicit milestones (AGENT_START/COM_INIT/MESSAGE_LOOP_START/TIMER_CREATED/ENUM_SCAN_BEGIN-COMPLETE/ATTACH/ADVISE/EVENT_RECEIVED/HEARTBEAT/SHUTDOWN/EXIT), heartbeat, scan/attach/event counters, HRESULT logging, dead-HWND cleanup, graceful unadvise/release.
- Observation-only preserved; no injection/registry/security changes.

### Prepared rerun (NOT EXECUTED)
- Workflow template: `Development/Phase753I941/workflows/phase753i941-x1-debug-rerun.yml` (gated by exact `YES_AUTHORIZE_PHASE753I941_X1_DEBUG_RERUN_DISPOSABLE`; no schedule/push). Case A agent-before-IE, Case B IE-before-agent, process exit/identity/ShellWindows comparison evidence.
- Standard-user proof remains NOT PROVEN on normal GH Actions admin runner (no account-permission changes allowed).

### Tests
- `Development/Phase753I941/scripts/Stage1Validation.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS

Reports: `Development/Phase753I941/reports/X1_AGENT_RELIABILITY_FIX_REPORT.md`, `Development/Phase753I941/reports/I941_EVIDENCE_INDEX.md` (`phase75-ie-integration`).

## 63. Phase 7.5.3I.9.4.1 - X1 debug rerun result (authorized, 2026-12-26)

**Status: RERUN EXECUTED (disposable windows-2022). Outcome C — Partial event capture (core external COM integration proven; gaps remain).**

- Preserved: Sections 1-62 unchanged. No registry/security/account changes.

### Run
- https://github.com/Playerz-4/ie-reborn/actions/runs/51947392482 (`phase75-ie-integration`).
- x64 agent SHA256 `6CECEE6B70A1A92E74F19810B4EE7301FF0136122C334247A0CF8F994CCB0FFE`; x86 `F80F34FA2A4233467F27040D5C920CE8E145CC302A7F415109FA9C48A6FA8BF8`.

### Proven
- Agent stayed alive with zero IE windows (Case A alive-before-IE=True; periodic scans/heartbeats).
- Genuine IE discovered post-launch: x64 `iexplore.exe` PID 8112 HWND 393348 (Case A).
- `IWebBrowser2` obtained, connection point found, `EVENT_ADVISE_SUCCESS` (cookie 4).
- Real DWebBrowserEvents2 events received from genuine IE: BeforeNavigate2, NavigateComplete2 `https://example.com/`, DocumentComplete `https://example.com/`.
- Case B (IE before agent): first scan count=2, discovered existing IE PID 7572, Advise success (cookie 5), real BeforeNavigate2 received.
- Agent-before-IE and IE-before-agent both worked.

### Gaps / not proven
- BeforeNavigate2 URL field misparsed in executed build (logged nav flag `256`; source parsing fix committed after rerun — needs rerun to confirm URL text in logs).
- Standard-user/admin-free NOT proven (runner `runnervm4wwbs\runneradmin`, admin=True, High Mandatory Level; no account-permission changes allowed).
- x86 agent runtime not tested.
- Full multi-window/lifecycle/OnQuit/restart matrix incomplete.
- No IPC/CEF integration (by design).

### Classification
- **Outcome C — Partial event capture.** Core milestone (external per-user agent discovers genuine IE and receives real DWebBrowserEvents2 navigation events) is evidenced; full acceptance (standard-user proof, x86 runtime, complete lifecycle, clean BeforeNavigate2 URL logging in rerun) not yet met.

Reports/evidence: `Development/Phase753I941/reports/X1_AGENT_RELIABILITY_FIX_REPORT.md`, `Development/Phase753I941/reports/I941_EVIDENCE_INDEX.md`, `Development/Phase753I941/Rerun/51947392482/*` (`phase75-ie-integration`).

## 64. Phase 7.5.3I.9.4.2 - X1 final acceptance verification (Stage 1 prepared, 2026-12-26)

**Status: STAGE 1 PREPARED. Runtime NOT EXECUTED (no separate authorization).**

- Preserved: Sections 1-63 unchanged. No registry/security/account changes.

### Stage 1 verification
- Source verified: timer dispatch uses returned timer ID (`msg.wParam==timer`); heartbeat/message loop/continuous scan present; BeforeNavigate2 parsing corrected (`URL=rgvarg[5]`, `Flags=rgvarg[4]`, `TargetFrameName=rgvarg[3]`, `cArgs>=7`). No injection/registry-write APIs.
- Prior runtime (51947392482) evidenced core COM integration (alive-before-IE, genuine IE discovery, IWebBrowser2, Advise, real DWebBrowserEvents2 BeforeNavigate2/NavigateComplete2/DocumentComplete, IE-before-agent). Gaps: executed build had BeforeNavigate2 URL misparse (fixed in source), x86 runtime not tested, lifecycle incomplete, standard-user NOT proven (admin/High runner).

### Prepared (not dispatched)
- Workflow: `Development/Phase753I942/workflows/phase753i942-x1-final-acceptance.yml` (gate `YES_AUTHORIZE_PHASE753I942_X1_FINAL_ACCEPTANCE_DISPOSABLE`; build x86/x64+hash; x64 Case A/B + multi-window/close/restart; x86 Case A/B; read-only EPM/identity evidence; workspace cleanup).
- Standard-user: will be `STANDARD_USER_VERIFICATION_NOT_AVAILABLE` on GH Actions admin runner; no account creation/policy changes allowed. External standard-user disposable VM needed for real proof.

### Tests
- `Development/Phase753I942/scripts/Stage1Validation.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS

### Outcome
- **Outcome E — Inconclusive (Stage 1 only).** Final acceptance not met. Do not start I.9.5.

Reports: `Development/Phase753I942/reports/X1_FINAL_ACCEPTANCE_REPORT.md`, `Development/Phase753I942/reports/I942_EVIDENCE_INDEX.md` (`phase75-ie-integration`).

## 65. Phase 7.5.3I.9.4.2 - X1 final acceptance runtime (authorized, 2026-12-26)

**Status: RUNTIME EXECUTED. Outcome B — Core COM integration proven, secondary validation incomplete.**

- Preserved: Sections 1-64 unchanged. No registry/security/account changes.

### Run
- https://github.com/Playerz-4/ie-reborn/actions/runs/51952900712 (`phase75-ie-integration` @ `4e58349`, auth `YES_AUTHORIZE_PHASE753I942_X1_FINAL_ACCEPTANCE_DISPOSABLE`).
- x64 agent SHA256 `649293CDDDD7026C0304B867FAD0FAE132EEC3F8335B05F74DCA23F0E810F175`; x86 `23A963AEEA3F11C927D92960D4F8952AC7F0C627BA00ADAB75BC969BEC8F0B52`.

### Proven (PASS)
- Agent alive without IE (x64+x86 Case A, alive_before_ie=True).
- Agent-before-IE discovery (x64 PID 2532/HWND 131594; x86 agent attached PID 3224).
- IE-before-agent discovery (x64 PID 7592/HWND 459130; x86 PID 6764/HWND 394112).
- Genuine IE identification (`iexplore.exe` path/PID/HWND).
- IWebBrowser2 + DWebBrowserEvents2 FindConnectionPoint + Advise (cookies recorded).
- BeforeNavigate2 correct URLs (fixed parse): `about:blank`, `http://127.0.0.1:31337/`, `https://example.com/`, `...?second=1`, `...?after_close=1`, `...?restart=1`, `...?case=b`, `...?x86=1`, `...?x86b=1`.
- NavigateComplete2 / DocumentComplete (`about:blank`, `https://example.com/`).
- x64 runtime and x86 runtime (cross-arch COM marshal worked).
- Multiple windows (separate object attached, nav captured, OnQuit observed, remaining window nav after close).
- Restart recovery (IE restarted PID 7992/HWND 131988 rediscovered/reattached, nav captured).
- Windows security unchanged.

### Not proven / incomplete
- Genuine standard-user operation: `STANDARD_USER_VERIFICATION_NOT_AVAILABLE` (runner `runnervm4wwbs\runneradmin`, admin=True, High Mandatory Level; no account/policy changes allowed).
- Exhaustive lifecycle/stress matrix not completed.

### Classification
- **Outcome B — Core COM integration proven, secondary validation incomplete.** Not Outcome A.

Reports/evidence: `Development/Phase753I942/reports/X1_FINAL_ACCEPTANCE_REPORT.md`, `Development/Phase753I942/reports/I942_EVIDENCE_INDEX.md`, `Development/Phase753I942/Rerun/51952900712/*` (`phase75-ie-integration`).

## 66. Phase 7.5.3I.9.5 - ReB0rn Integration Agent and Authenticated IPC Integration (Stage 1, 2026-12-26)

**Status: STAGE 1 PREPARED / IMPLEMENTED. Runtime NOT executed (no separate authorization). Outcome E (prep/inconclusive runtime).**

- Preserved: Sections 1-65 unchanged. No registry/security/account changes. No CEF rendering changes.

### Previous evidence (X1)
- Run 51952900712 (I.9.4.2, Outcome B): genuine IE COM integration proven (discovery, IWebBrowser2, DWebBrowserEvents2 Advise, correct BeforeNavigate2 URL, NC2/DC, multi-window, restart, x86+x64). Standard-user NOT proven (admin runner).

### Existing IPC/auth reused (no new protocol)
- Reused `Development/Phase75` IPC: `IpcServer/Client/Auth/Crypto/Identity/Protocol/Bootstrap/NamedPipe`, `CefHostIpcBridge`, `NavigationRouter`. CNG HMAC-SHA256, DPAPI bootstrap, OS identity checks, nonce/session/message validation, replay/duplicate/expiry/size/URL validation, no unauthenticated fallback.

### Integration implemented (Stage 1)
- `RebornIeIntegrationAgentI95` (`Development/Phase753I95/src/RebornIeIntegrationAgentI95.cpp`): captures genuine IE DWebBrowserEvents2, normalizes events, enqueues bounded queue (512, explicit drop log), forwards BeforeNavigate as authenticated `NavigationRequest` via existing `IpcClient`/bootstrap; COM STA not blocked by pipe I/O. Reconnect on disconnect. URL diagnostics redact query/fragment/userinfo.
- `IpcHostSmoke` + `LoggingBridge` (`Development/Phase753I95/src/*`): existing `IpcServer` + `CefHostIpcBridge` + `NavigationRouter`; logs received/authenticated/validated/accepted.
- Minimal explicit bridge extension: `CefHostIpcBridge` opt-in `allow_external_ticket_creation` for authenticated external-agent requests (agent has no pre-created router ticket). Default mode unchanged for existing BHO/host path.
- New test: `Development/Phase75/tests/external_agent_ipc_tests.cpp` (external-agent-style authenticated nav -> router accepted; two browser instances).

### Topology
- Genuine IE -> ReB0rn Integration Agent (per-user) -> bounded queue -> existing authenticated named pipe -> IpcServer/bridge -> NavigationRouter. No registry, no injection, no security weakening.

### Build/tests (Stage 1)
- `Development/Phase753I95/scripts/Stage1Validation.ps1`: PASS
- `Development/Phase753I9/scripts/I9InvariantTests.ps1`: PASS
- `Development/Phase753I6/scripts/HklmBhoExperiment.Tests.ps1`: 8/8 PASS
- MSVC x86/x64 builds and existing IPC auth/navigation tests: NOT run locally (no MSVC); workflow prepared to build+run.

### Gated runtime workflow (NOT dispatched)
- `Development/Phase753I95/workflows/phase753i95-authenticated-ipc-runtime.yml` (gate `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE`). Build+unit tests always; runtime only on exact authorization. No registry/security/account changes.

### Limits/blockers
- Runtime not executed. Standard-user proof unavailable on admin GH Actions runner.
- Only BeforeNavigate forwarded over current protocol; NC2/DC/OnQuit logged locally (protocol extension needed for typed forwarding).
- Do not claim CEF rendering inside genuine IE.

### Reports / commits
- Reports: `Development/Phase753I95/reports/AUTHENTICATED_IPC_INTEGRATION_REPORT.md`, `Development/Phase753I95/reports/I95_EVIDENCE_INDEX.md` (`phase75-ie-integration`).
- Feature commit: `phase75-ie-integration` `5ae2826`.

## 67. Phase 7.5.3I.9.5 - Authenticated IPC integration runtime addendum (authorized, 2026-12-26)

**Status: RUNTIME EXECUTED. Outcome C — Partial (authenticated IPC/session proven; navigation message delivery to router NOT proven).**

- Preserved: Sections 1-66 unchanged. No registry/security/account changes. No CEF rendering.

### Runs
- 51961122106: invalid (agent build failed; workflow lacked fail-fast) — no agent runtime evidence.
- 51962485099 / 51963712893: build fixes; final successful run https://github.com/Playerz-4/ie-reborn/actions/runs/51963712893 (`phase75-ie-integration` @ `493d1e0`, auth `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE`).

### Builds/tests (PASS)
- x64 `RebornIeIntegrationAgentI95.exe` SHA256 `F2F6A4A545E04CCAD3D4A7842D969B592865D5298843C558A637468089D04FD6`; x86 `A2AF07F37A25B130F8379295437AC953B16D0D7C76D815CCFA76C971018639A8`. Host smoke x64 `1E850DEB69222FEDFCB035E80BF864C81A099CE931CD9DA40A3B51B9EFD6D54C`, x86 `366D2CBFC7EACB5A6160885DBD179DB92847CE1BC7AF2AD8D840A6D1E34331F9`.
- CI: `Phase75IpcAuthTests` PASS, `Phase75IpcNavigationTests` PASS, `Phase75ExternalAgentIpcTests` PASS (x64+x86).

### Proven (PASS)
- Agent start/COM STA init (x64 + x86 agent builds).
- Genuine IE discovery + IWebBrowser2 + DWebBrowserEvents2 Advise (multiple windows attached in Case A).
- Authenticated IPC connect/auth/session ready (agent logs) confirmed by host-side log `IPC_SESSION_READY` for all 4 sessions (x64 Case A pid 6836, Case B 4812, reconnect 7144, x86 2008) with clean disconnects.
- Reconnect/auth after host restart: PASS at session level (new session established).

### Not proven
- Genuine IE navigation event -> normalized message -> `IPC_MESSAGE_SEND/ACK` -> host `IPC_MESSAGE_RECEIVED/VALIDATED` -> `ROUTER_EVENT_ACCEPTED`: **NOT PROVEN**. Workflow navigation trigger failed (`no_ie_window` from ShellWindows helper); no BeforeNavigate2 captured/sent.
- Standard-user: NOT PROVEN (`runnervm4wwbs\runneradmin`, admin=True).

### Classification
- **Outcome C — Partial.** Authenticated IPC/session proven; end-to-end navigation delivery to router not demonstrated. Synthetic external-agent IPC test passed in CI, but not genuine IE runtime proof.

Reports/evidence: `Development/Phase753I95/reports/AUTHENTICATED_IPC_INTEGRATION_REPORT.md`, `Development/Phase753I95/reports/I95_EVIDENCE_INDEX.md`, `Development/Phase753I95/Rerun/51963712893/*` (`phase75-ie-integration`).

## 68. Phase 7.5.3I.9.5 - genuine navigation-delivery gap closure rerun (authorized, 2026-12-26)

**Status: RUNTIME EXECUTED. Core chain PASS (Case A + reconnect + x86). Overall matrix PARTIAL due one identified/fixed bridge bug (Case B).**

- Preserved: Sections 1-67 unchanged. No registry/security/account changes. No CEF rendering.

### What changed / why old trigger failed
- Old trigger (run 51963712893) failed at workflow navigation step (`no_ie_window`) despite genuine IE present/advised; no BeforeNavigate2 fired. Fixed workflow to serve deterministic local loopback page, wait for `EVENT_ADVISE_SUCCESS`, and drive genuine IE via retrying ShellWindows COM `Navigate2` with unique nav IDs/bounded timeouts (`11f97b4`, `1a956dd`).

### Final run
- https://github.com/Playerz-4/ie-reborn/actions/runs/51968874595 (success). Auth `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE`. Ref `phase75-ie-integration` @ `1a956dd`.
- Builds/tests PASS x64+x86: Phase75IpcAuthTests, Phase75IpcNavigationTests, Phase75ExternalAgentIpcTests, Stage1/I9/I6 validations.

### End-to-end chain evidence (PROVEN)
- **Case A (x64, agent before IE, 2 windows):** agent pid 2132 session 5587682960793015706. Genuine IE `iexplore.exe` PID 6396 HWND 131552 advised. BeforeNavigate2 seq=1 url `http://127.0.0.1:31337/nav?case=A&id=caseA-20261226153716-bcc6e8d2` received/normalized -> IPC send/ACK type=5 ticket=1 -> host RECEIVED/AUTHENTICATED/VALIDATED -> ROUTER_EVENT_ACCEPTED browser=131552 ticket=1. Seq=2 (same window) and seq=3 (second HWND 131768, browser 131768) also accepted.
- **Reconnect (x64, after host restart):** new session 2136576344527705038 pid 6348; genuine IE PID 8308 HWND 262296; BeforeNavigate2 -> IPC send/ack type=5 -> host authenticated/validated/ROUTER_EVENT_ACCEPTED.
- **x86 agent:** session 6114291523870447018 pid 5032 (arch x86); genuine IE PID 8280 HWND 263046; BeforeNavigate2 -> IPC send/ack type=5 -> host authenticated/validated/ROUTER_EVENT_ACCEPTED.

### Case B anomaly (real bridge bug, fixed not rerun)
- IE-before-agent case: BeforeNavigate2 received/sent (session 14833628557968880274, browser 262946 ticket=1) but host returned ROUTER_EVENT_REJECTED (ack type=6). Cause: external-ticket mode reused client ticket_id for router lookup and collided with Case A router ticket 1. Fix committed: `CefHostIpcBridge` external mode now always creates host-owned router ticket (`c69263b`), not runtime-rerun.

### Standard-user
- NOT PROVEN (`runnervm4wwbs\runneradmin`, admin=True). No account/policy changes.

### Outcome
- **Core gap closed (evidence-proven):** genuine IE navigation -> BeforeNavigate2 -> Integration Agent -> authenticated IPC -> IpcServer/CefHostIpcBridge -> NavigationRouter explicit acceptance. **Overall matrix: PARTIAL** pending rerun of Case B with fix.

Reports/evidence: `Development/Phase753I95/reports/AUTHENTICATED_IPC_INTEGRATION_REPORT.md`, `Development/Phase753I95/reports/I95_EVIDENCE_INDEX.md`, `Development/Phase753I95/Rerun/51968874595/*` (`phase75-ie-integration` `a197993`).

## 69. Phase 7.5.3I.9.5 - Case B rejection fix verified (authorized, 2026-12-26)

**Status: PASS for Case B fix and for genuine navigation-delivery chain (Case A/B/reconnect/x86).**

- Preserved: Sections 1-68 unchanged. No registry/security/account changes. No CEF rendering.

### Root cause (from 51968874595 Case B)
- External-ticket bridge used client-supplied `ticket_id` as router lookup key; Case B correlation ticket_id=1 collided with Case A router ticket 1 -> identity mismatch -> ROUTER_EVENT_REJECTED / NavigationRejected (type 6). IPC auth/validation succeeded.

### Fix
- `CefHostIpcBridge` external mode: host always creates host-owned router ticket (`CreateAndRoute`); client ticket_id is correlation only. Duplicate protection keyed by (session,browser,client_correlation_ticket); session cleanup. Ack echoes client correlation ticket_id; server preserves request message_id. Browser/session/URL/state validation preserved. (`c69263b`, hardened `4d5c41b`, test fix `b2012de`).

### Regression tests (CI PASS x64/x86)
- New `Phase75ExternalAgentIpcRegressionTests`: Case B collision (two sessions same correlation id=1 both accepted), duplicate rejected, legitimate separate accepted, browser/session mismatch rejected, ack correlation preserved.
- Existing: Phase75IpcAuthTests, Phase75IpcNavigationTests, Phase75ExternalAgentIpcTests PASS.

### Runtime verification (PASS)
- Run https://github.com/Playerz-4/ie-reborn/actions/runs/51973695088 (auth `YES_AUTHORIZE_PHASE753I95_AUTHENTICATED_IPC_RUNTIME_DISPOSABLE`, `phase75-ie-integration` @ `b2012de`).
- Case A (x64): session 15042762494159261876, genuine IE PID 3000 HWND 197042; 2 navs + second window (HWND 131772) -> ROUTER_EVENT_ACCEPTED, acks type 5.
- Case B (x64, IE before agent): session 6863500698033712803, genuine IE PID 7204 HWND 197420, nav `...?case=B&id=caseB-b8d102f8` ticket=1 -> host RECEIVED/AUTHENTICATED/VALIDATED/ROUTER_EVENT_ACCEPTED, ack type 5 (previously rejected).
- Reconnect (x64): session 8917247396538568517, IE PID 4456 HWND 262898 -> ACCEPTED.
- x86 agent: session 15138326315807465658 (x86), IE PID 6476 HWND 328522 -> ACCEPTED.

### Standard-user
- NOT PROVEN (GH Actions admin/High). No account/policy changes.

Reports/evidence: `Development/Phase753I95/reports/AUTHENTICATED_IPC_INTEGRATION_REPORT.md`, `Development/Phase753I95/reports/I95_EVIDENCE_INDEX.md`, `Development/Phase753I95/Rerun/51973695088/*` (`phase75-ie-integration` `b15b52e`).

## 70. Phase 7.5.3I.9.6 - Navigation Router to CEF 156 host integration (Stage 1, 2026-12-26)

**Status: PARTIAL (implementation hardened; existing CI smoke/build pending; no new authorized genuine-IE/CEF runtime experiment dispatched).**

- Preserved: Sections 1-69 unchanged. No registry/security/account changes. No CEF sandbox disable. No CEF-in-genuine-IE rendering claim.

### Existing architecture
- CEF 156 host: `Development/Phase75C` (`RebornCefHostRuntime`, `RebornNavigationBridge`, standalone host) over Phase73E CEF layer (`CefRuntime/Manager/Client`, `BrowserNavigationController`, `CefFrame::LoadURL`). CEF 156.0.35+Chromium 8078.149 pinned/sha256-verified in CI; sandbox ON/bootstrap.exe.
- I.9.5 path proven: genuine IE -> Integration Agent -> authenticated IPC -> IpcServer/CefHostIpcBridge -> NavigationRouter acceptance.

### Integration changes
- `RebornCefHostRuntime`: accepts external-agent correlation ticket IDs (host creates host-owned router ticket when missing; client correlation preserved in ack), preserves browser/session ownership + duplicate protection, maps external browser_instance_id -> CEF browser instance (direct/initial-mapped/on-demand create) before CEF dispatch. No new IPC protocol, no second router.

### Evidence level
- Level 1 (router->CEF dispatch code path): present.
- Level 2 (actual CEF navigation): existing controlled Phase75C smoke/CI covers authenticated IPC->router->CEF dispatch (not genuine-IE external-agent chain). CI triggered by push (existing workflow) - results to be recorded.
- Level 3 (CEF rendered inside genuine IE content area): NOT achieved/proven.

### Blockers
- Need authorized runtime experiment proving genuine IE I.9.5 chain -> Phase75C CEF host -> CEF navigation lifecycle with correlation (Level 2 for external-agent path).
- Level 3 requires separate design/proof; do not claim.
- Standard-user NOT proven.

Report: `Development/Phase753I96/reports/CEF_ROUTER_HOST_INTEGRATION_REPORT.md` (`phase75-ie-integration` `c234d0b`).
