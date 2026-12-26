# Phase 7.5.3I.9.1 — BHO Pre-Load Discovery, Enumeration & Eligibility Investigation

## Status
**INCONCLUSIVE (leading documented candidate identified). No repair attempted.**

Read-only investigation only. No registry writes, no registration/activation experiments, no IE/policy/security setting changes, no workflow dispatch, no local machine changes.

## 1. Executive summary
- I.9/I.9 rerun (run 51923834046) proved the instrumented ReB0rn BHO DLL was **not loaded** into the observed genuine IE x64 frame (PID 3716) or x86 tab (PID 5668) during a controlled navigation. ETW (Microsoft-Windows-Kernel-Process, image-load keyword 0x40, level 0x4) was verified, captured (131072 bytes, 382 ImageLoad / 73 ImageUnload, 0 lost), decoded, and showed 142/163 image-load events for the two IE PIDs with normal modules visible; **0** matches for `Phase75AtlIeIntegration` / `ie_reborn`. ATL log missing. Rollback verified.
- The registration used in I.9 was the I.6-scope HKLM 64-bit + WOW6432Node CLSID/InprocServer32/ThreadingModel + BHO discovery/NoExplorer for target CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}` only. This matches the core documented BHO discovery pattern (HKLM BHO key + COM inproc server + IObjectWithSite).
- **Leading documented candidate (not confirmed on this runner):** Enhanced Protected Mode (EPM)/AppContainer incompatibility. Microsoft docs state that when EPM/AppContainer is active, IE loads BHOs/toolbars only if registered as AppContainer-compatible (`CATID_AppContainerCompatible` `{59fb2056-d625-48d0-a944-1a85b5ab2640}`); incompatible BHOs are not loaded. ReB0rn has **no** AppContainerCompatible category registration. IEToEdge (known-good MS BHO on the same runner image family, I.5) **does** have that category. Also, an EPM/AppContainer content process may be unable to load a DLL from a non-AppContainer-readable path (runner build workspace path). We lack direct runner EPM/Isolation/Integrity-level evidence for the I.9 run.
- **Root cause identified:** **No (not definitively).** Classification: **F. Inconclusive**, with leading candidate **E/B (EPM/AppContainer eligibility/compatibility restriction)**.

## 2. I.9 evidence recap (verified)
- Run: https://github.com/Playerz-4/ie-reborn/actions/runs/51923834046 (SUCCESS; rollback/upload succeeded). Artifacts: `Development/Phase753I9/Rerun/*`.
- x64 frame PID 3716 `C:\Program Files\Internet Explorer\iexplore.exe -Embedding` (ppid 992). x86 tab PID 5668 `C:\Program Files (x86)\Internet Explorer\IEXPLORE.EXE` SCODEF:3716 CREDAT:17410 /prefetch:2 (ppid 3716).
- DLL hashes: x64 `E5FB0092611832266C8EF3DBDC667253BF7D8BDE2E77A46B4A97774BBA9D04FC` (0x8664), x86 `24022D91D998620423A1E3067A7F206BB604F270655D3C4BA053C918693F71D2` (0x014C).
- ETW: provider `Microsoft-Windows-Kernel-Process` `{22FB2CD6-0E7B-422B-A0C7-2FAD1FD0E716}`, keyword 0x40 image-load, level 0x4. start/stop RC=0. ETL 131072 bytes. 382 ImageLoad + 73 ImageUnload, 0 lost. Decoded by tracerpt.
- Trace: 142 image-load events for PID 3716 (0x00000E84), 163 for PID 5668 (0x00001624). Normal modules visible. `Phase75AtlIeIntegration` matches 0; `ie_reborn` matches 0.
- Navigation: about:blank, local loopback (served YES, port 54972), https://example.com.
- BHO diagnostics: no module, no ATL log, no DllMain/GetClassObject/SetSite/Advise/BeforeNavigate2.
- Rollback: Ok=true, removed 8 values/6 keys, 0 errors.

## 3. Documentation research (authoritative)
- **BHO discovery/registration:** IE reads `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects` and loads CLSIDs listed as subkeys (CLSID subkey, not named value). BHO is COM in-proc server implementing `IObjectWithSite`. (Microsoft Learn "Browser Helper Objects: The Browser the Way You Want It", archived MSDN; Microsoft TechCommunity AskPerf "The Basics of Browser Helper Objects"; MSKB 179230 archive.)
- **NoExplorer:** optional BHO discovery value used to prevent Explorer shell loading while keeping IE BHO loading (common documented pattern; CodeProject BHO article shows `NoExplorer`=dword 1). I.5 observed both String "1" (IEToEdge) and DWORD 1 (Web Test Recorder).
- **64-bit/32-bit:** 32-bit IE uses WOW6432Node views; 64-bit uses 64-bit view. 64-bit Windows can run 32-bit/64-bit tab processes depending on settings (`TabProcGrowth`/EPM settings). (MS KB 2716529; IE11 64-bit docs.)
- **Add-on policy:** "Add-on List" (`Policies\Ext\CLSID`, CLSID->0/1/2) and "Deny all add-ons unless specifically allowed in the Add-on List" (`RestrictToList`) control allow/deny; `RestrictToList` absent means the "deny unless listed" mode is not set by that value. (Microsoft Learn IE policy CSP / IE11 GPO docs; Geoff Chappell `CoInternetExtensionAllowed` notes.)
- **EPM/AppContainer:** "When this feature is enabled, add-ons such as toolbars, browser helper objects (BHOs), and extensions are loaded only if they are compatible with Enhanced Protected Mode. ... Add-ons that are incompatible with Enhanced Protected Mode are not loaded..." (MS Learn "Enhanced Protected Mode add-on compatibility"). "With AppContainer is turned on, IE11 checks the add-on registration for an AppContainer compatible flag. If it's present, the BHO or toolbar loads and runs. If it isn't present, the BHO or toolbar is blocked..." (MS "Enhanced Protected Mode on desktop IE"). Registration requires CATID `AppContainerCompatible` `{59fb2056-d625-48d0-a944-1a85b5ab2640}` and EPM-compatible implementation; DLL must be in AppContainer-readable location (MS EPM guidance; EricLaw StackOverflow note on ACLs).
- **IE mode / Edge:** unrelated to genuine IE desktop process; our test used genuine `iexplore.exe`.

## 4. BHO discovery requirements (documented vs observed)
| Requirement | Documented | I.9 observed/planned |
|---|---|---|
| HKLM BHO discovery key (64-bit view) | Yes | Present during test (`Browser Helper Objects\{CLSID}` created) |
| HKLM WOW6432Node BHO discovery key | Yes for 32-bit IE | Present during test |
| COM CLSID + InprocServer32 (64-bit) | Yes | Present (absolute DLL path) |
| COM CLSID + InprocServer32 (WOW6432) | Yes for 32-bit IE | Present |
| ThreadingModel | Apartment/Both/Free/Neutral | Apartment |
| Implements IObjectWithSite | Yes | Yes in code; standalone COM QI S_OK in prior experiments |
| DLL architecture matches process | Required | x64 DLL for x64 frame, x86 DLL for x86 tab |
| NoExplorer | Optional (Explorer suppression) | DWORD 1 (both views) |
| AppContainerCompatible category | Required when EPM/AppContainer active | **NOT registered** |
| AppContainer-readable DLL path | Required when EPM/AppContainer active | **Workspace build path** (`D:\a\ie-reborn\ie-reborn\build\...`), not Program Files; ACL/AppContainer readability unknown |

## 5. Global extension eligibility analysis
- I.4 (runner baseline, read-only): HKCU `Internet Explorer\Main` `Enable Browser Extensions` = `yes`. No `NoExtensions` value observed. No HKCU/HKLM IE Restrictions keys found. FeatureControl had only HelpPane/prevhost/wmplayer entries.
- **Interpretation:** no evidence that global browser extensions were disabled by that setting. Not a complete global-eligibility proof (other settings may exist).
- Missing: I.9-run snapshot of `EnableEnhancedProtectedMode`/`Isolation`/Zone 3 `2500` / `TabProcGrowth` / IE ESC effective settings.

## 6. Per-add-on eligibility / blocking analysis
- Target CLSID `{D7A4B8C1-6D31-4F2A-9E55-100000000001}`: absent before apply (I.9 hklm_before). Not present in any Policies\Ext\CLSID evidence (I.4/I.5 had only IEToEdge CLSID).
- `Policies\Ext\CLSID` on baseline runner listed only `{1FD49718-1D00-4B19-AF5F-070AF6D5D54C}` = "1". `RestrictToList` / `ListBox_Support_CLSID` absent. (I.4/I.5)
- **Interpretation:** Add-on List policy existed but "deny unless specifically allowed" was not evidenced as enabled. Also Web Test Recorder BHO was registered but not listed in Policies\Ext\CLSID, weakening a simple "not listed => blocked" conclusion. No per-addon disabled-addons state captured.
- Missing: `HKCU\Software\Microsoft\Windows\CurrentVersion\Ext\Settings\{CLSID}` / compatibility flags / disabled state during run.

## 7. Policy analysis
- No explicit RestrictToList/NoAddOns evidence from I.4. IE ESC state not captured.
- Administrative policy could still affect loading via mechanisms not captured (zone policy, protected-mode policy, addon management). Unknown.

## 8. Protected Mode / integrity / compatibility analysis
- **Most relevant documented condition:** EPM/AppContainer compatibility. MS docs are explicit: incompatible BHOs not loaded when EPM active; IE checks AppContainer-compatible registration flag/category.
- ReB0rn registration lacks CATID_AppContainerCompatible and lacks any AppContainer compatibility signaling. It also has no evidence of AppContainer-readable install location (DLL path was under GitHub Actions workspace).
- I.9 process evidence shows normal IE frame/tab processes but does **not** capture integrity level, AppContainer SID/capabilities, or EPM setting.
- **Conclusion:** EPM/AppContainer incompatibility is a strong, documented, behavior-consistent candidate. It is **not confirmed** because runner EPM state and process integrity were not captured.

## 9. Architecture and process analysis
- Observed architecture is normal LCIE: x64 frame (iexplore.exe -Embedding) + x86 tab (IEXPLORE.EXE, SCODEF points to frame). Both covered by process snapshots and ETW PID-filtered counts.
- A BHO would be expected to load in IE processes that host browsing (tab/content process and/or frame depending). Both were traced; neither loaded DLL.
- No evidence of another omitted IE process loading the DLL.

## 10. Registration comparison (I.5 vs ReB0rn)
| Aspect | IEToEdge BHO | Web Test Recorder BHO | ReB0rn (I.9 temp) |
|---|---|---|---|
| HKLM dual-arch BHO+CLSID | Yes | Yes | Yes |
| InprocServer32 + Apartment | Yes | Yes | Yes |
| ProgID/TypeLib | Yes | Yes | No |
| VersionIndependentProgID | Yes | Yes | No |
| Implemented Categories | `{59FB2056-D625-48D0-A944-1A85B5AB2640}` (AppContainerCompatible) | None | **None** |
| PreApproved | Yes | No | No |
| Policies\Ext\CLSID listed | Yes (=1) | No | No |
| DLL location | Program Files (Edge/WebTestRecorder) | Program Files | **Workspace build dir** |
| Observed loaded by IE | Not measured | Not measured | Not loaded |

Notable: IEToEdge has AppContainerCompatible category; ReB0rn does not. Web Test Recorder lacks it too, but its runtime load state is unknown.

## 11. ETW evidence review
- ETW started before IE launch (RC=0), stopped after quit (RC=0), ETL decoded, 0 lost events.
- 382 image loads / 73 unloads total; 142 for PID 3716, 163 for PID 5668. Baseline modules visible. No Phase75AtlIeIntegration/ie_reborn path. Confirms "not loaded in observed processes" (high confidence).
- ETW cannot prove COM discovery/enumeration decisions. It only proves image-load presence/absence.

## 12. Hypothesis matrix
| Hypothesis | Supporting evidence | Contradicting evidence | Missing evidence | Confidence |
|---|---|---|---|---|
| A. IE never enumerated target BHO registration | No DLL load/log; registration not listed in Policies\Ext\CLSID | Registration was in documented HKLM BHO locations; no direct enumeration trace | IE BHO enumeration trace/COM activation logs | Low |
| B. IE enumerated CLSID but rejected by eligibility/policy | No load despite correct basic registration; EPM/AppContainer docs say incompatible add-ons not loaded | No direct rejection log; RestrictToList absent | EPM setting, process integrity, add-on manager state, rejection event | Medium (as class), Low (specific) |
| C. Global browser-extension setting disabled third-party extensions | None | I.4 showed `Enable Browser Extensions=yes`; no NoExtensions | Full I.9-run policy/settings snapshot | Low |
| D. Per-add-on restriction disabled target CLSID | Policies\Ext\CLSID listed only IEToEdge | RestrictToList absent; Web Test Recorder not listed but registered; target CLSID not pre-existing | Ext\Settings disabled state, Add-on Manager state | Low |
| E. IE process architecture/integrity/EPM condition prevented loading | EPM docs: incompatible BHOs not loaded; missing AppContainerCompatible category; DLL in workspace path; WS2022 IE context | No runner EPM/integrity evidence; Web Test Recorder also lacks category but unknown load state | EPM/Isolation/TabProcGrowth/2500 settings; process integrity/AppContainer; DLL ACL | **Medium (leading candidate)** |
| F. Registration structure differs from documented BHO requirements | Missing ProgID/TypeLib/AppContainerCompatible category | Core BHO docs require HKLM BHO key + COM inproc + IObjectWithSite only; I.6/I.8 matched those | Whether IE11 on WS2022 enforces extra metadata | Low-Med |
| G. Documented Windows/IE compatibility limitation prevents intended integration | IE retired trajectory; EPM/LCIE hardening; admin-needed HKLM | IE still ran; IEToEdge BHO registered/known-good on same image | Definitive MS statement for WS2022 IE11 third-party BHO | Low |
| H. Another unidentified pre-load condition | All observed behavior (no load) | N/A | Discovery/COM/EPM/CodeIntegrity traces | Medium |

## 13. Root-cause classification
**F. Inconclusive.**

Leading documented candidate: **EPM/AppContainer eligibility restriction (subcategory of B/E)** — missing `CATID_AppContainerCompatible` registration and potentially non-AppContainer-readable DLL path would cause IE to block/not load the BHO when EPM/AppContainer is active. This is **not confirmed** because I.9 evidence does not include runner EPM state or process integrity/AppContainer context.

## 14. Confidence level
- High: BHO DLL not loaded in observed IE processes (ETW + modules + no DllMain).
- Medium: EPM/AppContainer incompatibility is a plausible, documented explanation consistent with symptoms.
- Low: exact active gate on this runner.

## 15. Remaining unknowns
- Was EPM/Protected Mode/AppContainer active for IE content/tab process on the WS2022 runner?
- Process integrity levels for PID 3716/5668.
- Did IE enumerate the BHO CLSID list but skip due to EPM compatibility check?
- Is workspace DLL path readable by AppContainer/EPM content process?
- Was Web Test Recorder actually loaded by IE on this runner?
- Policies\Ext/RestrictToList effective behavior in this exact image.

## 16. Architecture feasibility assessment
- **Genuine IE + BHO (product goal):** technically possible only where IE loads third-party BHOs. Requires HKLM registration (admin-requiring) per MS docs/observed baseline; HKCU not evidenced. If EPM is active, also requires EPM/AppContainer-compatible registration and AppContainer-readable install location (Program Files) plus compatible implementation — all increase deployment/admin complexity.
- **Admin-free per-user requirement:** conflicts with documented HKLM BHO discovery baseline and with Program Files/AppContainer-readable install constraints. No supported per-user genuine-IE BHO discovery path demonstrated.
- **Standalone per-user IE Reborn host (CEF/Chromium/Blink in own process):** realistic for admin-free per-user product; **not** "CEF inside genuine IE" and must not be presented as such.

## 17. Recommendation for I.10 (not started)
1. Do **not** start blind BHO repair.
2. If continuing genuine-IE BHO path: run a separately authorized read-only/diagnostic capture on disposable runner for EPM/Isolation/TabProcGrowth/Zone 2500, process integrity, and Policies\Ext/RestrictToList/Ext\Settings; and/or a separately authorized experiment that places a signed/test DLL in an AppContainer-readable location and registers CATID_AppContainerCompatible **only if** security/product constraints allow (admin + EPM-compatibility implications). Do not weaken security.
3. If admin-free per-user is mandatory: choose standalone IE Reborn host architecture and stop claiming genuine-IE BHO integration.

## Final rule
No BHO repair performed. I.10 not started. No claim that root cause is definitively identified.