# Phase 7.5.3I.9.3 — Administrator-Free Genuine Internet Explorer Integration Alternatives

## Status
**READ-ONLY INVESTIGATION COMPLETE. No registry writes / no experiments / no security changes / no workflow dispatch.**

## 1. Executive summary
- **Non-negotiable requirements:** (1) integrate with genuine `iexplore.exe`; (2) normal install/update/operation admin-free.
- **BHO path (current):** blocked. I.9 proved no DLL image load in genuine IE (ETW). I.9.1 identified EPM/AppContainer as leading undocumented-on-runner blocker candidate. I.9.2 classified as **B (Partial HKCU support only)**: per-user COM registration works (I.3 CoCreateInstance/QI S_OK), but **IE BHO discovery is HKLM-documented** and HKCU discovery was negative in I.3.
- **Best candidate (evidence-based, unproven at runtime):** **B/C hybrid — External COM automation integration agent (per-user process) + existing authenticated IPC + CEF host**, optionally paired with a visible per-user IE UI surface (Extensions/MenuExt) only as a launcher/UI affordance, *not* as navigation-event source.
- **Why:** `IShellWindows` + `IWebBrowser2` + `DWebBrowserEvents2` are documented Microsoft COM automation interfaces for enumerating/controlling Internet Explorer/Shell browser windows and receiving navigation events. This requires no in-process BHO DLL, no HKLM BHO discovery, no admin, no registry writes for the core attach/event path. It integrates with real `iexplore.exe`. But it is **not a BHO** and is **not runtime-proven in this project** (timing/race/EPM/multi-tab behavior must be validated by a separately authorized disposable-runner experiment).
- **In-process per-user alternatives (Explorer Bar/Desk Band/Toolband):** can access browser object and receive DWebBrowserEvents2 when loaded, but discovery/registration is not established as admin-free per-user for genuine IE; component-category/COM registration is machine-oriented in docs; EPM/AppContainer in-process restrictions remain. **Not a supported admin-free replacement.**
- **URLSearchHook/MenuExt/toolbar button:** not navigation-event integration mechanisms for normal HTTP/HTTPS browsing.

## 2. Previous BHO findings (baseline)
| Phase | Result | Meaning |
|---|---|---|
| I.3 (HKCU x64, 51668100443) | COM S_OK, QI(IObjectWithSite) S_OK; IE no load; no DllMain/log | HKCU COM works; HKCU BHO discovery did not load BHO in genuine IE |
| I.6 (HKLM dual-arch) | COM/QI S_OK; IE no load | Correct HKLM discovery/registration still not loaded by IE |
| I.8 (instrumented) | No DllMain/GetClassObject/SetSite; ETW capture failed | No in-process load observed |
| I.9 rerun (51923834046) | ETW verified/captured/decoded; 382 loads/73 unloads/0 lost; 0 ReB0rn image-load matches in frame PID 3716 / tab PID 5668 | DLL not loaded in observed IE processes (Outcome E) |
| I.9.1 | EPM/AppContainer leading candidate; not confirmed | In-process BHO may be blocked by EPM compatibility/category/path |
| I.9.2 | Classification B: Partial HKCU support only | COM per-user possible; BHO discovery HKLM-documented/admin-requiring |

Code baseline (reusable): `Development/Phase75/src/atl/AtlBho.*` sinks `DIID_DWebBrowserEvents2` via `IObjectWithSite`/`IWebBrowser2`; `Development/Phase75/src/ipc/BhoIpcBridge.*` routes tickets over authenticated named-pipe IPC; `NavigationRouter` exists. Event-handling logic is reusable; the in-process BHO attachment mechanism is the blocked part.

## 3. Explorer Bar / Band Objects investigation (Candidate A)

### What docs say
- Microsoft "Create Custom Explorer Bars, Tool Bands, and Desk Bands" (Win32/Shell): Explorer Bars/Band Objects are COM objects in-proc; implement `IDeskBand` (+ `IObjectWithSite`, `IDockingWindow`, `IInputObject`, `IPersistStream`, optionally `IContextMenu`). Explorer Bar also registered for component category: Vertical = `CATID_InfoBand`, Horizontal = `CATID_CommBand`; Desk Band = `CATID_DeskBand`. Tool bands use different registration and no CATID.
- Registration includes CLSID registration and component-category registration. Doc states "you must register the CLSID... same way as any other... in-process server", and component category registration determines object type/container.
- Per-user Explorer Bar UI/settings: `HKCU\Software\Microsoft\Internet Explorer\Explorer Bars\{CLSID}` can hold BarSize etc. (per-user settings/cache). The post-setup component category Enum under HKCU is a cache ("Do not tamper with the Enum key"). This is **not** proof of per-user install/activation registration.
- Explorer Bars obtain site/browser via `IObjectWithSite::SetSite`; can query for `IWebBrowser2` and sink `DWebBrowserEvents2` (same event model as BHO). They load when shown/hosted by IE for that window.

### Assessment
| Question | Finding |
|---|---|
| IE supports it? | Documented (Explorer Bars/bands). |
| Per-user install supported? | Not documented. COM class + component category registration is machine-oriented (HKCR/HKLM). HKCU Explorer Bars key is settings/cache, not full registration. |
| HKCU COM registration sufficient? | Unverified/likely insufficient for discovery/category; component category registration normally machine-wide. |
| In-process COM activation required? | Yes (DLL loaded into IE). |
| Access relevant browser object? | Yes, via `IObjectWithSite` -> `IServiceProvider`/`IWebBrowser2`. |
| Receive navigation events? | Yes (can subscribe to DWebBrowserEvents2) while loaded. |
| EPM compatibility? | Same in-process constraints as BHO: needs AppContainer/EPM compatibility when EPM active; DLL path/ACL/category constraints apply. Unverified for ReB0rn. |
| x86/x64 IE? | Needs matching bitness DLL and registration. |
| Machine-wide registration required? | Likely yes for class/category discovery. Not admin-free. |
| Suitable for IE ReB0rn? | **Partial technically, poor fit for admin-free silent integration.** Visible bar UI; requires user/show state or explicit loading; not a transparent BHO replacement. |

**Conclusion:** Explorer Bar is a genuine IE in-process extension with browser-object access, but **not a proven admin-free per-user route** and not silent. Same EPM/in-process risks as BHO.

## 4. Per-user IE extension investigation (Candidate B)

### HKCU\Software\Microsoft\Internet Explorer\Extensions\{GUID}
- Documented as per-user browser toolbar/menu extension buttons (custom commands). Registration values include CLSID/Script/Exec/ClsidExtension/MenuText/HotIcon/Icon etc.
- Behavior: executes on user click (COM object via IOleCommandTarget/IOleCreateToolbarExtension pattern, script URL, or executable). Not automatically loaded as a persistent navigation sink; no BeforeNavigate2 subscription lifecycle.
- Admin-free: **yes for HKCU registration**. Genuine IE: yes. Real navigation events: **no (not by itself)**. Not a BHO replacement.

### HKCU\Software\Microsoft\Internet Explorer\MenuExt
- Per-user context-menu extension. Invokes script on context-menu click. No persistent nav event sink. Admin-free yes; nav-event integration no.

### HKCU\Software\Microsoft\Internet Explorer\Explorer Bars\{CLSID}
- Per-user settings/cache for Explorer Bars (see Candidate A). Does not by itself register/activate a COM component.

### Assessment
These are **per-user UI command extension points**. They can launch a per-user ReB0rn helper process (admin-free) but cannot themselves observe all HTTP/HTTPS navigations. Useful only as optional launcher/UI trigger in a hybrid design.

## 5. URLSearchHook investigation (Candidate C)

- Microsoft docs (`IURLSearchHook`): called by IE when IE cannot determine protocol of an address; used to translate unknown address strings into URLs (search hook). Registered under `HKCU/HKLM\Software\Microsoft\Internet Explorer\URLSearchHooks` (per docs/registry convention; per-user possible in HKCU).
- Receives only unresolved/unknown-protocol cases, not ordinary HTTP/HTTPS navigations. No persistent browser-object event sink, no DWebBrowserEvents2, no tab/window lifecycle.
- **Not suitable** for ReB0rn navigation routing.

## 6. External COM automation investigation (Candidate D - primary)

### Mechanism
A per-user process (ReB0rn Integration Agent), started by the user (no admin), uses documented COM automation:
- `CoCreateInstance(CLSID_ShellWindows, ...) -> IShellWindows` (documented Shell window collection; includes Internet Explorer and Explorer windows).
- Enumerate `IShellWindows` (`get_Count`/`Item`) to obtain each window's `IDispatch`, then `QueryInterface(IWebBrowser2/IWebBrowserApp)`.
- Filter to genuine IE instances (e.g. `IWebBrowser2::get_FullName` ends with `iexplore.exe`; check `get_HWND`; check type/location URL behavior). Do not assume all Shell windows are IE.
- Query `IConnectionPointContainer` on the browser object and `FindConnectionPoint(DIID_DWebBrowserEvents2)` / `Advise` to receive events.
- Optionally subscribe to `DShellWindowsEvents` (`WindowRegistered`/`WindowRevoked`) via `IShellWindows::Advise`-equivalent connection point container on ShellWindows to discover new windows without polling.

### Events (documented DWebBrowserEvents2)
Relevant: `BeforeNavigate2` (DISPID_BEFORENAVIGATE2, can set Cancel), `NavigateComplete2`, `DocumentComplete`, `NavigateError`, `NewWindow2/NewWindow3`, `OnQuit`, `WindowActivate/Move/Resize` etc. This matches the project's existing event model in `AtlBho.*`.

### Feasibility analysis
| Property | Assessment |
|---|---|
| Admin-free | **Yes.** User-mode process, no registration, no HKLM/HKCU writes required. |
| Genuine `iexplore.exe` integration | **Yes.** Attaches to real running IE instances. |
| In-process BHO? | **No.** External out-of-process COM automation client. Must not be called BHO. |
| Receives real navigation events | **Documented yes** for DWebBrowserEvents2 on IWebBrowser2/IE; runtime proof in this project still required. |
| BeforeNavigate2 cancel possible | **Documented yes** (event has Cancel parameter). Cross-process COM marshalling delivers out params per COM rules; latency/race must be tested. |
| New window discovery | Possible via DShellWindowsEvents + periodic reconciliation; race exists. |
| Multi-window/tab | Must enumerate all ShellWindows items and maintain per-browser map by HWND/browser identity. IE tab model (LCIE frame+tabs) means events may be seen on frame/browser objects exposed by automation; must validate. |
| EPM/security | No DLL injection/hooks. Uses documented COM automation. Runs at same-user integrity (default medium). Should not require disabling Protected Mode/EPM; but cross-integrity/AppContainer restrictions may limit access in some configurations - **unverified**. |
| x86/x64 | COM automation is marshaled across process boundaries; a 64-bit agent can automate 32-bit IE via COM proxy/stub marshaling (IDispatch/DWebBrowserEvents2 are automation-compatible). **Documented in COM, project-unverified.** |
| Timing/race | **Real risk.** Agent may miss navigations that occur before attach or during window creation. Needs startup + window-registration monitoring. |
| Existing code reuse | Reusable: `NavigationRouter`, `BhoIpcBridge`/IPC protocol client pieces (adapted), URL normalization/event handling logic. Not reusable as-is: `IObjectWithSite` in-process attachment. |

### Critical unknowns (must be runtime-proven)
1. Can a same-user external process subscribe to DWebBrowserEvents2 on a running genuine IE11 instance on Windows 11/WS2022 and receive BeforeNavigate2 for real http(s) navigation?
2. Are events delivered for the frame/tab objects exposed by IShellWindows in IE11 LCIE/EPM mode?
3. Can BeforeNavigate2 cancellation work reliably cross-process before IE commits navigation?
4. Can we observe new windows/tabs promptly enough (WindowRegistered/polling)?
5. Any access denied under Protected Mode/EPM from a normal medium-integrity per-user agent?

## 7. IShellWindows feasibility
- **Documented:** yes (MS Learn IShellWindows). Provides `Count/Item/_NewEnum/FindWindowSW/Register/Pending/OnNavigate/OnActivated...` and can expose browser windows via IDispatch.
- **Admin-free:** yes (COM activation of CLSID_ShellWindows is a standard per-user-callable system COM object).
- **Genuine IE:** yes, IE registers in ShellWindows; must filter out Explorer windows.
- **Risk:** includes Explorer windows; item identity/lifetime management required; some windows may be inaccessible depending on integrity.

## 8. DWebBrowserEvents2 feasibility
- **Documented:** yes (MS Learn DWebBrowserEvents2). Source is IWebBrowser2/WebBrowser control; includes BeforeNavigate2, NavigateComplete2, DocumentComplete, NewWindow2/3, OnQuit, NavigateError etc.
- **External subscription:** standard COM connection-point pattern (`IConnectionPointContainer::FindConnectionPoint(DIID_DWebBrowserEvents2)` + `Advise`). COM supports out-of-process sinks with marshaling for dispatch interfaces.
- **Project fit:** matches existing AtlBho event handling almost 1:1.
- **Not proven here:** runtime delivery/timing on target IE11 environment.

## 9. EPM and security compatibility
- No security setting changes proposed.
- In-process candidates (BHO/Explorer Bar) inherit EPM/AppContainer in-process restrictions: category/ACL/compatibility required; likely admin install impact.
- External COM automation candidate avoids in-process DLL loading/EPM category requirement but may face COM access restrictions under EPM/UAC/IL boundaries. Must be validated without weakening settings.
- No DLL injection, no hooks, no `--no-sandbox`, no policy/Defender/ASR/UAC changes.

## 10. x86/x64 analysis
| Mechanism | x64 IE frame | x86 IE tab | Notes |
|---|---|---|---|
| BHO (in-process) | Needs x64 DLL+HKLM reg | Needs x86 DLL+HKLM WOW6432Node reg | Blocked (discovery/load) |
| Explorer Bar (in-process) | x64 DLL + category | x86 DLL + category | Same in-process constraints |
| HKCU Extensions/MenuExt | N/A (UI command) | N/A | Not nav sink |
| URLSearchHook | in-process/COM; arch-specific | arch-specific | Not suitable |
| External COM automation | Single per-user agent can use COM marshaling to talk to both; IWebBrowser2/DWebBrowserEvents2 are dual/automation-compatible | same | Preferred: one x64 (or AnyCPU) agent; must confirm marshaling on IE11 |

## 11. Hybrid architecture evaluation

### Proposed hybrid (candidate)
1. **Genuine IE (`iexplore.exe`)** - unchanged, real browser.
2. **ReB0rn Integration Agent (per-user, no admin)** - external process discovers IE windows via `IShellWindows`, subscribes to `DWebBrowserEvents2`, emits normalized events.
3. **Authenticated IPC** - existing pipe/protocol/auth (`Phase75/src/ipc/*`, BhoIpcBridge protocol side) reused.
4. **Navigation Router / CEF Host** - existing components reused.
5. **Optional HKCU Extensions launcher** - per-user button/menu entry to start agent/UI; *not* nav-event source.

### Strengths
- No BHO DLL load into IE; no HKLM BHO discovery; admin-free.
- Uses documented COM automation.
- Preserves genuine IE and existing CEF/IPC/router architecture.

### Limitations / risks
- Not in-process: cannot guarantee pre-navigation interception as tightly as BHO in all races.
- Must handle attach timing (missed initial nav), window discovery, reconnect, duplicates.
- BeforeNavigate2 cancel across process is documented but needs runtime validation for latency/reliability.
- Some IE configurations may restrict automation access (unverified).
- Must not be described as BHO or "CEF inside genuine IE" until real event routing/rendering is proven.

## 12. Comparison matrix

| Mechanism | Per-user registration | In-process | Receives navigation events | EPM compatibility | Admin-free potential |
|---|---|---|---|---|---|
| Traditional BHO | Unsupported/Unverified (HKCU discovery not documented; I.3 negative) | Yes | Documented yes (when loaded) | Unverified/blocked candidate (missing AppContainer category/path) | **Unsupported** for discovery |
| Explorer Bar | Unverified (HKCU settings only; COM/category likely machine-wide) | Yes | Documented yes when loaded/shown (IWebBrowser2+DWebBrowserEvents2) | Same in-process EPM constraints as BHO | **Unverified/likely no** |
| Tool band | Unsupported for per-user (HKLM-documented pattern) | Yes | Possible via site, but tool-band UI role; not nav integration | In-process EPM constraints | **No** |
| IE toolbar extension (HKCU Extensions) | Documented per-user (HKCU) | No (launches script/COM/exe on click) | **No** (click-triggered only) | Not applicable (not in-process sink) | **Yes** (but not nav integration) |
| MenuExt | Documented per-user (HKCU) | No (script on context click) | **No** | N/A | **Yes** (but not nav integration) |
| URLSearchHook | Documented registration; per-user possible | In-process COM handler | **No** (only unresolved protocol/address translation) | In-process constraints | **No** for required nav events |
| External COM automation (IShellWindows+DWebBrowserEvents2) | Not applicable (no registration required) | No (external process) | **Documented yes** (DWebBrowserEvents2); project runtime unverified | Likely better than in-process DLL (no BHO load), but COM access under EPM unverified | **Yes** |

## 13. Root-cause and feasibility conclusions
- Root cause of BHO path remains **inconclusive** at loader-eligibility level (I.9.1/9.2): HKCU discovery unsupported/negative; HKLM discovery documented but still no load (EPM/AppContainer leading candidate).
- **Admin-free in-process BHO/Explorer Bar is not established.**
- **Admin-free external COM automation is technically plausible and documented** for genuine IE, but not runtime-proven in this repo/environment.
- Classification for I.9.3: **B (supported external COM integration route identified as candidate) / C (hybrid viable as candidate)** — *candidate only, not proven by runtime event capture*.

## 14. Recommended integration architecture
**Recommended next candidate (not implemented):** External per-user "ReB0rn IE Integration Agent" (no admin, no IE in-process DLL) that:
- enumerates/monitors genuine IE windows via `IShellWindows` (+ DShellWindowsEvents/polling reconciliation),
- attaches `DWebBrowserEvents2` sinks to each `IWebBrowser2`,
- normalizes BeforeNavigate2/NavigateComplete2/DocumentComplete/NewWindow3/OnQuit into existing router/IPC messages,
- talks to existing authenticated IPC/CEF host.
Optional: HKCU Extensions button to launch agent (admin-free convenience only).

Do **not** call this a BHO. Do **not** claim "CEF inside genuine IE" until real IE-originated event -> router -> IPC -> CEF rendering is proven.

## 15. Remaining uncertainties
- Runtime DWebBrowserEvents2 delivery/cancel reliability for IE11 on WS2022/Win11 with default security.
- Timing: initial navigation before agent attach.
- EPM/Protected Mode COM access from same-user external agent.
- LCIE tab/frame object identity and event duplication across frame/tab.
- Whether BeforeNavigate2 fires for all desired navigations (redirects, new tabs, Protected Mode transitions).

## 16. Separate runtime experiment plans (NOT EXECUTED)

### Plan X1 — External COM automation smoke (preferred, no registry writes)
**NOT EXECUTED — AWAITING SEPARATE EXPLICIT AUTHORIZATION**
1. Environment: disposable `windows-2022` runner (same as prior), user context, no admin registry writes.
2. Registration: none.
3. IE: launch genuine `iexplore.exe` (visible/minimized as needed), navigate to `about:blank`, then local loopback URL, then https URL.
4. Agent: small test harness uses `IShellWindows` to find `iexplore.exe` IWebBrowser2 instances, subscribes to `DWebBrowserEvents2`.
5. Capture: log BeforeNavigate2/NavigateComplete2/DocumentComplete/OnQuit with timestamp, PID, HWND, URL, frame/top-level, Cancel decision.
6. Success criteria: real BeforeNavigate2 observed for real IE navigation with actual URL; no security setting changes.
7. Also test: start agent after IE already open; start IE after agent.
8. Multi-window: open 2 IE windows and verify event attribution.
9. x86/x64: observe 64-bit/32-bit IE processes as in I.9.
10. EPM: record Protected Mode/EPM/Zone 3 2500 settings read-only; do not alter.
11. Evidence: harness logs, process inventory, screenshots optional, ETW not required.
12. Cleanup: close IE/harness; no registry/file leftovers outside workspace.

### Plan X2 — Explorer Bar per-user feasibility (only if X1 fails)
**NOT EXECUTED — AWAITING SEPARATE EXPLICIT AUTHORIZATION**
- Would require registry writes (HKCU COM/category/Explorer Bar keys) and in-process DLL; higher risk and likely not sufficient given in-process EPM concerns. Do not run without separate explicit authorization and exact key list.

## 17. Final rule
No code/registry/security changes made. No workflows dispatched. Do not start I.10 or any runtime registration/activation experiment without separate explicit authorization.
