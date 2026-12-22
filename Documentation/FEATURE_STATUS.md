# Feature status

Legend:

- `Implemented and tested` — the code exists, it is covered by an automated
  test, and the test passes in CI.
- `Built` — the code exists and compiles in CI, but there is no automated
  test that exercises it.
- `Partial` — the code exists with known gaps.
- `Unfinished` — not implemented. No fake UI is presented as working.

| Area | Status | Notes |
|---|---|---|
| Original archive extracted and inspected | Implemented and tested | `Build/Validate-SourceTree.ps1` verifies the SHA-256 on every CI run. Analysis in `Documentation/ORIGINAL_FILES.md`. |
| PE inspection of the original binaries | Implemented and tested | `Development/scripts/inspect-pe.py`, standard library only, read-only. |
| Authentic IE frame, tabs, address bar, toolbar, favourites, menus, status bar | Built | Provided by the untouched Microsoft `iexplore.exe` / `ieframe.dll`. |
| IE add-in (BHO) container and HWND discovery | Built | `Development/AddIn/ierb_bho.cpp`; compiles for x64 and x86 in CI. |
| Out-of-process Chromium browser host | Built | `Development/Browser/`; CEF 156 via the sandboxed bootstrap. |
| Blink and V8 rendering | Built | Supplied by the Chromium runtime. |
| Chromium sandbox | Built | `no_sandbox` stays 0; the host refuses to start without a sandbox object. |
| Source tree validation | Implemented and tested | `Build/Validate-SourceTree.ps1`. |
| Chromium API surface check | Built | `Build/Check-CefApi.ps1` verifies 18 headers and the symbols the project calls. |
| Chromium download with checksum verification | Implemented and tested | `Build/Get-CefDistribution.ps1`; the "Acquire Chromium" job is green in CI. |
| **HTTPS-first navigation policy** | **Implemented and tested** | `Development/Chromium/ierb_urlpolicy.*`; 27 test cases. |
| Default to HTTPS for a bare host | Implemented and tested | Verified by unit test. |
| HTTP to HTTPS upgrade of eligible navigations | Implemented and tested | Applied in the frame, in the host and in `OnBeforeBrowse`. |
| Loopback and private-range hosts keep HTTP | Implemented and tested | Verified by unit test. |
| HSTS support and persistence | Implemented and tested | `HstsStore`, persisted in `hsts.txt`. |
| Certificate errors are never ignored | Implemented and tested | The policy enum has no ignore value; the host does not override `OnCertificateError`. |
| Insecure connections are labelled as such | Built | The status bar shows "Not secure". |
| HTTPS for update checks and the extension store | Implemented and tested | Verified by unit test. |
| **Local browser profiles** | **Implemented and tested** | `Development/Profiles/ierb_profiles.*`; 8 test cases. Isolated cache, download and extension directories, switching, safe removal. |
| Profile switching in the interface | Partial | The policy and the store exist; the dialog still needs to drive them. |
| Microsoft profile integration | Partial | `GetUserNameW` only. No sign-in, no token, no credential access. |
| **Downloads manager** | **Implemented and tested** | `Development/Downloads/ierb_downloads.*`; 11 test cases. History, state machine, progress, persistence. |
| Pause, resume and cancel of a download | Built | Driven by the CEF callback while it is alive. |
| Open the file, open the containing folder, clear the history | Built | Classic dialog, already wired. |
| **DevTools integration** | **Implemented and tested** | `Development/DevTools/ierb_devtools.*`; 8 test cases. F12 and Ctrl+Shift+I, panel availability. |
| DevTools panels | Built | Elements, Console, Sources, Network, Performance, Memory, Application come from the Chromium frontend. |
| Lighthouse | **Unfinished** | The Chromium Embedded Framework does not bundle the Lighthouse frontend. The panel is reported as unavailable instead of being advertised. |
| CRX2 and CRX3 validation and unpack | Built | `Development/Extensions/Install-Crx.ps1`; rejects malformed headers and zip-slip paths. |
| Unpacked extension loading | Built | `--load-extension` from `extensions.txt`. |
| Extension management interface | Partial | The add-ons dialog edits the extension paths; there is no `chrome://extensions` parity. |
| Manifest V3 behaviour | Unverified | Depends on what CEF 156 supports for each extension. |
| Toolbar pinning of extensions | Unfinished | No fake buttons are created. |
| Browser level themes | Partial | The theme dialog stores a theme and an accent colour. The IE frame itself can not be skinned through a Chrome theme API, so only the browser's own controls change. |
| Theme previews, installation and removal | Unfinished | The storage exists; the preview and the install flow do not. |
| Add-ons menu | Built | Per-user, reversible IE extension buttons with real icons. |
| Browser start-up, shutdown and restart | Partial | The host starts, runs a message loop and shuts down. The smoke test covers the start and the shutdown. |
| Page rendering and JavaScript execution | Unverified | They are Chromium's behaviour; no automated test drives a real page yet. |
| Navigation | Partial | The policy is tested; the end to end navigation is not. |
| Pinning to the toolbar, full add-on parity | Unfinished | — |

## What is not claimed

* Lighthouse is **not** available and is not advertised.
* No feature is described as working without a test or a build log.
* The IE frame overlay is **experimental**: Trident still runs underneath the
  Chromium content. See `Documentation/LIMITATIONS.md`.
* The browsers' own controls are themed; the Microsoft frame is not, because
  Microsoft code cannot be re-skinned by an add-on.
