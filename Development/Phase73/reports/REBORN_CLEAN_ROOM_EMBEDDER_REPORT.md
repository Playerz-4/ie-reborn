# Clean-Room ReB0rn Chromium Embedder Report (Phase 7.3D.1B)

**Date:** 2026-12-23  
**Status:** INVESTIGATION ONLY — no code copied from Jade, no Chromium downloaded/built, no renderer launched

## 1. Definition

A clean-room ReB0rn embedder would be a ReB0rn-authored browser host built against official Chromium Content API (or an equivalent BSD-licensed embedder such as CEF) without copying Jade GPL-3.0 implementation code. It would preserve the approved architecture:

`Genuine IE -> ReB0rn BHO -> Navigation Router -> Navigation Tickets -> ActiveX DocObject -> ReB0rn Vega Host -> Vega Chromium Renderer -> ReB0rn Bridge`

The renderer process remains replaceable behind `VegaHost`/`VegaProcess`/`BridgeProtocol`.

## 2. Technical realism (ESTIMATE with verified API anchors)

**Realistic in principle, high effort in practice.**

Verified anchors:
- Chromium Content API is designed for embedders (`content/public/README.md`, `ContentBrowserClient`/`ContentMainDelegate`/`WebContents`).
- `content_shell` demonstrates a minimal embedder using these interfaces (verified source inspection).
- CEF 156 already proves a BSD-licensed Chromium embedder can be packaged and sandbox-bootstrapped on Windows (local CEF 156.0.35 package, C2 companion build PASS x86/x64 CI `51281424269`).
- Phase 7.3D already defined ReB0rn-owned host/process/lifecycle/bridge/window contracts (source-only).

Required implementation areas (ESTIMATE):
1. **Browser main/bootstrap**: `ContentMain`/`ContentMainRunner` (or CEF equivalent) with sandbox bootstrap; no `--no-sandbox`.
2. **Browser client**: `ContentBrowserClient` subclass for navigation, context menu/download policy, permission defaults, lifecycle.
3. **Renderer host window**: `WebContents` view attached to a parent HWND supplied by ActiveX DocObject (`HostWindowContract`).
4. **IPC bridge**: named pipe with per-user ACL, client PID validation (`GetNamedPipeClientProcessId`), message framing/length limits, request IDs/ticket IDs (`BridgeProtocol` rules).
5. **Navigation/ticket enforcement**: only host-issued, single-use tickets can trigger renderer navigation.
6. **Profile/process management**: per-tab/per-profile `%LOCALAPPDATA%\IE-Reborn\Profiles\...`; process startup/exit/crash reporting.
7. **Packaging**: per-user copy/layout, HKCU-only COM registration for BHO/DocObject only (separately authorized), no services.

## 3. Required Chromium/Windows interfaces (ESTIMATE)

| Area | Likely API / mechanism | Notes |
|---|---|---|
| Process entry/sandbox | `ContentMain`/`CefExecuteProcess` + Windows sandbox bootstrap (`sandbox_info`) | Must preserve sandbox; on Windows no admin required |
| Browser lifecycle | `ContentMainDelegate`, `ContentBrowserClient`, `BrowserMainParts` | ReB0rn-owned implementation |
| Web contents | `WebContents::Create`, `WebContentsView`, HWND parenting | Needs careful focus/resize/input handling |
| Navigation control | `NavigationController::LoadURL`, load handlers | Must accept only ticket-authorized navigations |
| IPC | Win32 named pipe (`CreateNamedPipeW`/`ConnectNamedPipe`), overlapped I/O or thread, JSON/line framing | Must enforce per-user ACL + PID identity |
| Window hosting | Win32 HWND `SetParent`/`MoveWindow`/`ShowWindow`/focus; ActiveX in-place site rects | Cross-process HWND embedding is sensitive but feasible in principle |
| Downloads/permissions | Content/Cef handlers; default deny where appropriate | No arbitrary filesystem command channel |
| Crash/exit | process handle wait / `GetExitCodeProcess` | Already modeled in `VegaProcess` |

## 4. Compatibility with existing ReB0rn host interfaces

| Interface | Fit | Notes |
|---|---|---|
| `VegaConfig.h` | GOOD | Needs real `vega_binary_path`/profile/pipe config; already sandbox/per-user oriented |
| `VegaProcess.h/.cpp` | GOOD | Launch command line/profile/pipe construction fits; guarded launch remains correct until verified binary exists |
| `VegaLifecycle.h` | GOOD | State machine is renderer-agnostic |
| `VegaHost.h` | GOOD | `HostNavigationRequest` carries `tab_id/url/ticket_id`; events map to URL/title/load/crash |
| `HostWindowContract.h` | MEDIUM | HWND bounds/attach/detach fits; focus/accelerator/input routing still needed in DocObject side |
| `BridgeProtocol.h` | GOOD (base) | Direction rules and required fields fit; needs concrete transport/framing/auth implementation |

No interface changes required by this investigation (ESTIMATE). Future additive fields (window handle handshake, auth nonce, protocol version) should remain backward-compatible.

## 5. Windows 11 / per-user / security fit

- Windows 11 runtime: **FEASIBLE** for Chromium/CEF-based renderer process (Windows 10+ baseline). ESTIMATE.
- Per-user install: **FEASIBLE** (user-owned binaries in `%LOCALAPPDATA%\IE-Reborn\bin`, profiles in `%LOCALAPPDATA%\IE-Reborn\Profiles`, HKCU-only COM registration). ESTIMATE.
- No HKLM/admin/service: **FEASIBLE** by design choice.
- Sandbox: **REQUIRED and feasible** if bootstrap is implemented correctly (CEF precedent).
- Genuine IE ActiveX hosting on Win11: **UNRESOLVED** (separate blocker; see Windows 11 report).

## 6. Costs and risks

| Risk | Level | Notes |
|---|---|---|
| Chromium build/infra cost | HIGH | Full Chromium checkout/build is heavy; CEF reduces but still substantial |
| Embedder engineering complexity | HIGH | Content API lifecycle, sandbox, GPU, input, accessibility, downloads, crashes |
| Security review surface | HIGH | IPC auth, ACLs, command validation, navigation ticket enforcement |
| Extension runtime | VERY HIGH | Not provided by content shell; `//extensions` integration is active migration work |
| IE hosting on Win11 | BLOCKING / UNRESOLVED | Renderer can run, but genuine IE DocObject/BHO path is not proven |
| Legal/SBOM | MEDIUM-HIGH | Chromium BSD but third-party credits/codecs/CDM must be audited |

## 7. Recommendation for this option

A clean-room ReB0rn embedder is the **most constraint-compatible strategy** (no GPL-3.0 Jade code, can preserve sandbox, can be per-user, can fit existing interfaces). It is **not low-effort** and should not start with "build Chromium from scratch" unless necessary; reusing CEF 156's already-staged BSD-licensed embedder/runtime as the initial engine base is the lowest-risk implementation path while keeping the ReB0rn-owned host/bridge architecture. (This is an evidence-based recommendation, not a silent code substitution.)
