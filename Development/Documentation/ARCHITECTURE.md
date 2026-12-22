# IE Reborn — technical architecture

This document describes the architecture of IE Reborn: a self-contained
Windows application that keeps the classic Internet Explorer 11 interface and
identity while rendering the web with Blink and V8 from a directly embedded
Chromium content engine.

It replaces the earlier "BHO overlay" analysis in `Documentation/ARCHITECTURE.md`.
That document studied the question *"can the original `iexplore.exe` be made to
render with Blink?"*. This one studies the question that actually matters:
*"what does a real, shippable IE Reborn look like, and what does it cost?"*.

Status: the architecture described here is implemented. The proof of concept
is described in [`PROOF_OF_CONCEPT.md`](PROOF_OF_CONCEPT.md).

---

## 0. The decision in one paragraph

IE Reborn is **two separate components in one process tree**:

* an **IE Reborn application layer** — a native Win32 interface that
  reproduces the IE11 chrome (tab strip, address bar, navigation buttons,
  favourites bar, status bar, menus) and owns the browser's behaviour
  (navigation, tabs, favourites, downloads, extensions, themes, profiles,
  DevTools policy);
* a **Chromium content engine** — Blink, V8 and the Chromium network stack,
  embedded through the Chromium Embedded Framework (CEF), which renders the
  pages into a child window of the interface.

The two are separated by a single interface, `ierb::engine::IContentEngine`
(`Development/App/ierb_engine.h`). The application layer contains no Chromium
type, and the interface layer contains no Chromium type. Swapping or upgrading
the content engine is therefore an engine-side change only.

**Nothing in this project replaces, patches or substitutes `mshtml.dll`.**
Trident is not loaded, not shimmed and not emulated. The original IE11 binaries
in `Original/` are kept as an archive and as a design reference; they are not
part of the running application.

---

## 1. Why the original binaries cannot simply be reused

### 1.1 What the original archive contains

`Original/ie11.zip` (SHA-256 `8559f6f1…028a2cd`, 22 members, verified by
`Build/Validate-SourceTree.ps1`) contains:

| File | Role |
| --- | --- |
| `iexplore.exe` | the IE11 browser front end |
| `IEShims.dll` | shims for legacy web applications |
| `hmmapi.dll` | the "HTML mime/handler" API surface used by IE |
| `iediagcmd.exe` | IE diagnostic command line tool |
| `ieinstal.exe` | IE installer / update agent |
| `ielowutil.exe` | low level IE utility (cookies, configuration) |
| `ExtExport.exe` | extension export helper |
| MUI resources, Bing icon, install script | localisation and payload |

It does **not** contain `ieframe.dll` or `mshtml.dll`. Those two remain
protected components of Windows and are loaded from the operating system.

### 1.2 The Trident dependency

`iexplore.exe` is not a browser in the modern sense: it is a **shell** that
drives the Trident engine. The inspection of the archive's import tables shows
the relationship clearly:

* `hmmapi.dll` imports `URLMon` and `WININET` — the legacy networking stack;
* `ieinstal.exe` imports `URLMon`, `WINTRUST` and `AUTHZ`;
* `ielowutil.exe` imports the `WININET` cookie APIs;
* `iexplore.exe` resolves its *engine* functionality through `iertutil.dll`,
  i.e. through the shim/compat layer that ultimately reaches `mshtml.dll`.

The interface of IE11 and the engine of IE11 are therefore **separate but
tightly coupled**: the chrome talks to Trident through a large, undocumented,
COM-based contract (`mshtml.dll` + `ieframe.dll` + `iertutil.dll`). That
contract is:

* not documented for third parties,
* not extensible with a different rendering engine,
* not available on modern Windows (IE11 was removed from Windows 11 and its
  engine is disabled by the OS "Internet Explorer 11 retired" policy),
* bound to a process model (the tab process of the 2009 era) that does not
  match the Chromium multi-process model.

### 1.3 Why "swap `mshtml.dll` for `blink.dll`" is a dead end

This idea is sometimes proposed and it is worth stating plainly why it cannot
work:

1. **`blink.dll` is not a Chromium artefact.** Chromium ships `chrome.dll`
   (plus `chrome_elf.dll`, `libEGL.dll`, `libGLESv2.dll`, `vk_swiftshader.dll`,
   `v8_context_snapshot.bin`, …). There is no standalone "Blink DLL" that
   could stand in for `mshtml.dll`.
2. **The contract is different in kind.** `mshtml.dll` exposes `IWebBrowser2`,
   `IHTMLDocument`, `IHTMLWindow3` and friends. Blink exposes `blink::WebFrame`
   inside the Chromium content process, with a C++ API that changes every
   Chromium release and is not exported for third-party use.
3. **The process model is different.** Chromium runs the renderer in a
   sandboxed child process. `mshtml.dll` was designed to run inside the
   browser process (or a tab process of the same era).
4. **The licences are different.** `mshtml.dll` ships with Windows under the
   Windows licence; Chromium ships under BSD with additional obligations
   (see §6).

A "Trident-compatible shell around Blink" would therefore mean *writing a new
`mshtml.dll`*, not reusing one. That is a multi-year reverse-engineering
project with no guarantee of compatibility, and it would still leave the
modern web unsupported, because the compatibility work would have to happen
inside the compatibility layer rather than in a maintained engine.

**The IE Reborn project therefore takes the opposite route:** keep the IE11
*interface* — which is what people recognise — and rebuild it natively, and
put a supported, maintained engine behind it.

---

## 2. The component model

```
                    ┌──────────────────────────────────────────────┐
                    │        IE Reborn application layer           │
                    │  Development/App  (+ Development/Browser)    │
                    │                                              │
                    │  tab model · navigation policy · favourites  │
                    │  downloads · extensions · themes · profiles  │
                    │  DevTools policy · observable session state  │
                    └───────────────┬──────────────────────────────┘
                                    │  ierb::engine::IContentEngine
                                    │  (opaque tab handles only)
                    ┌───────────────▼──────────────────────────────┐
                    │        Chromium content engine               │
                    │  Development/Browser/ierb_cefengine.cpp      │
                    │  + CEF (Chromium Embedded Framework)         │
                    │                                              │
                    │  Blink renderer · V8 · network · DevTools   │
                    │  sandboxed renderer / GPU / utility procs    │
                    └──────────────────────────────────────────────┘
```

### 2.1 Module map

| Path | Layer | Depends on Chromium? | Depends on Windows? |
| --- | --- | --- | --- |
| `Development/App/ierb_app.*` | application layer | no | no |
| `Development/App/ierb_engine.h` | the seam | no | no |
| `Development/App/ierb_session.*` | application layer | no | no |
| `Development/App/ierb_theme.*` | application layer | no | no |
| `Development/App/ierb_extensions.*` | application layer | no | no |
| `Development/App/ierb_text.*` | application layer | no | no |
| `Development/Chromium/ierb_urlpolicy.*` | navigation policy | no | no |
| `Development/Browser/ierb_frame.*` | IE11-style interface | **no** | yes |
| `Development/Browser/ierb_cefengine.*` | content engine adapter | yes | yes |
| `Development/Browser/ierb_host.*` | CEF process/client plumbing | yes | yes |
| `Development/Interface/ierb_dialogs.*` | IE11-style dialogs | no | yes |

The separation is enforced by the build: the portable library `IERebornApp`
does not link CEF and does not include a Windows header, so the layering
cannot rot silently. The unit test runner compiles and runs it on every
platform.

### 2.2 The seam

`ierb::engine::IContentEngine` is the whole contract between the browser and
the engine:

```cpp
class IContentEngine {
public:
    virtual TabHandle CreateTab(uintptr_t view, const std::wstring& url) = 0;
    virtual void       DestroyTab(TabHandle tab) = 0;
    virtual NavigateResult Navigate(TabHandle, const std::wstring& url) = 0;
    virtual NavigateResult GoBack / GoForward / Stop / Reload (TabHandle) = 0;
    virtual NavigateResult SetZoom(TabHandle, int level) = 0;
    virtual NavigateResult ShowDevTools(TabHandle, uintptr_t parent) = 0;
    virtual NavigateResult Focus(TabHandle) = 0;
    virtual NavigateResult Resize(TabHandle, int width, int height) = 0;
    virtual NavigateResult Execute(TabHandle, const std::wstring& command) = 0;
    virtual std::wstring Version() const = 0;
    virtual std::wstring EngineName() const = 0;
};
```

A tab handle is an opaque `void*`. The application layer never learns what it
points at. A second engine adapter (a different Chromium build, a remote
rendering service, a test double) is a single new class plus a one-line
switch in `RunWinMain`.

### 2.3 The data flow of one navigation

1. The user types a URL and presses Enter, or clicks a favourites button.
2. The frame calls `ierb::app::Application::NavigateActive(raw)`.
3. The application layer applies the HTTPS-first policy
   (`ierb::urlpolicy::Evaluate`), updates the tab, and calls
   `IContentEngine::Navigate(handle, url)`.
4. The CEF adapter forwards to the CEF browser: `frame->LoadURL(url)`.
5. CEF reports back: `OnLoadingStateChange`, `OnLoadEnd`, `OnTitleChange`,
   `OnLoadError`.
6. The CEF client forwards the notifications to the application layer
   (`Application::OnLoadStateChanged`, …), which updates the tab model.
7. The frame is notified and repaints the title bar, the address bar, the
   button states, the status bar and the tab strip.
8. The application layer publishes the observable session state.

---

## 3. The interface layer: preserving versus recreating the IE11 chrome

### 3.1 What can legally and technically be reused

| Asset | Reuse? | Why |
| --- | --- | --- |
| `ieframe.dll` (the toolbar/frame UI) | **no** | not in the archive, protected Windows component, not redistributable |
| `mshtml.dll` (Trident) | **no** | protected Windows component; loading it would defeat the whole point |
| `iexplore.exe` and the other original binaries | **no** | proprietary Microsoft binaries; redistribution rights are not established (§6.1) |
| The *look and behaviour* of the IE11 chrome | **yes** | an interface is not copyrightable as such; it is recreated from scratch |
| The IE11 icon resources | **no** | Microsoft trademarks and artwork; the project ships its own icons |
| Public knowledge about IE11 behaviour (shortcuts, menu structure, status bar wording) | **yes** | facts and functional behaviour |

### 3.2 What is recreated

The interface is written from scratch with the Win32 API — no IE runtime, no
BHO, no injected DLL. `Development/Browser/ierb_frame.cpp` implements:

* a tab strip with individually drawn tabs, an active-tab accent border and a
  close button per tab (`WM_PAINT` on a custom window class);
* an address bar that is only refreshed while the user is not typing in it;
* the navigation buttons *Back*, *Forward*, *Stop*, *Refresh*, *Home*, drawn
  with the Segoe UI Symbol glyphs `←`, `→`, `×`, `↻`, `⌂`;
* a favourites bar, populated from the user's `%USERPROFILE%\Favorites\*.url`
  shortcut files and owned by the application layer;
* a status bar with the classic three panes (*Internet | Protected Mode: On*,
  the load state, and the engine / zoom / security pane);
* the classic menu bar (*File*, *Edit*, *View*, *Favorites*, *Tools*, *Help*)
  with the IE11 command set;
* the shortcuts: `Ctrl+T`, `Ctrl+W`, `Ctrl+N`, `Ctrl+O`, `Ctrl+J`, `Ctrl+L`,
  `Ctrl+0`, `F5`, `F11`, `F12`, `Ctrl+Shift+I`, `Esc`.

### 3.3 The visual identity

The chrome is painted with the classic IE11 palette (tab strip `#D8E5F3`,
active tab `#FFFFFF`, chrome `#F0F5FB`, accent `#0078D7`, text `#202C3C`),
but the colours now come from the **theme** of the application layer
(`ierb::theme::Theme`). The default theme reproduces the original IE11 look;
an imported theme repaints the chrome. The *content area is never themed* —
the page keeps its own colours, exactly as in the original browser.

### 3.4 Themes: the import format

A theme is a JSON document that a user can import:

```json
{
  "name": "IE Reborn Dark",
  "chrome_background": "#1E2A38",
  "tab_background": "#26374B",
  "tab_active_background": "#2E4258",
  "accent": "#4CA6E8",
  "text": "#E6EDF5",
  "font_family": "Segoe UI",
  "font_size": 9
}
```

`Development/App/ierb_theme.*` parses, validates and serialises it; the
import/export rules are unit tested. A theme file can be supplied on the
command line (`--theme=<file>`) or through the *Themes* toolbar button.

---

## 4. The content layer: direct Chromium embedding

### 4.1 The options that were considered

| Option | Verdict |
| --- | --- |
| **CEF (Chromium Embedded Framework)** | **Chosen.** The supported, documented way to embed Chromium. Gives Blink, V8, the network stack, DevTools, the extension loader, the sandbox and the GPU stack, with a stable C++ API and a pinned binary distribution that can be checksum-verified. |
| Raw Chromium content shell (`content/` + `//chrome` shell) | Possible but enormous: a full Chromium checkout, a custom browser process, and a build that takes hours per platform. No support commitment, no binary distribution to pin. |
| Chromium "headless shell" / `--remote-debugging-port` | Only a debugging transport, not an embeddable engine. Cannot host a native child window with an IE-style chrome around it. |
| **WebView2 (Edge WebView2)** | **Explicitly rejected.** It is a hosted browser runtime, not a content engine the application owns: navigation, extensions and DevTools are largely controlled by the host application, and the architecture would be "an Edge window with an IE skin" — exactly what this project must not become. The rejected experiment is kept in `Development/Rejected-WebView2/` as a record of the decision. |
| Servo / Ladybird | Interesting, but no stable embeddable SDK, no extension loader, no DevTools frontend. Not a realistic base for a browser product today. |
| Keeping Trident | Defeats the purpose: no modern web, no V8, no current TLS stack, engine disabled by the OS on modern Windows. |

### 4.2 What CEF gives us

CEF is Chromium with the browser chrome removed and a documented embedding API.
The parts IE Reborn needs are all present in the pinned distribution:

| Requirement | CEF surface used |
| --- | --- |
| Blink rendering | `CefBrowserHost::CreateBrowserSync` with `CEF_RUNTIME_STYLE_ALLOY` and a child window (`CefWindowInfo::SetAsChild`) |
| V8 JavaScript | the renderer process; verified at runtime by the Blink/V8 probe (§5.2) |
| Modern HTTPS | Chromium network stack; the HTTPS-first policy of `ierb::urlpolicy` is applied *before* the request leaves the browser, and certificates are never bypassed (`CertificatePolicy::Enforce`) |
| Chromium DevTools | `CefBrowserHost::ShowDevTools` (F12 and `Ctrl+Shift+I`) |
| Extensions / CRX | the Chromium extension loader; the application layer owns the registry and passes the directories through `--load-extension`; CRX packages are validated and unpacked by `ierb::extensions::UnpackCrx` with the ZIP reader in `ierb_zip.*`, so the browser needs no external archiver |
| Themes | not a Chromium feature — a browser feature, so it belongs to the application layer and repaints the native chrome (§3.4) |
| Downloads | `CefDownloadHandler`; the download state and history live in the application layer (`Development/Downloads`) |
| Profiles | `CefSettings::cache_path` per profile; the profile manager is `Development/Profiles` |
| Sandboxing | CEF's own sandbox; the bootstrap (`bootstrap.exe`) starts the sandboxed processes. The project never passes `--no-sandbox` and never disables it. |

### 4.3 The process and sandbox model

CEF runs the same multi-process model as Chromium:

```
IERebornBrowser.exe (browser process, holds the IE11-style frame)
├── renderer process  (Blink + V8, sandboxed)  ← one per tab group
├── GPU process       (sandboxed)
└── utility process   (sandboxed; network, storage, extensions)
```

The browser process owns the frame and the application layer; the renderer
process only ever sees the page. This is the security property the original
IE11 tab process tried to provide, and it is provided here by a maintained
engine.

The build uses `bootstrap.exe` and `USE_SANDBOX=ON`. `RunWinMain` refuses to
start when the bootstrap did not hand over a sandbox descriptor:

```cpp
// Never fall back to --no-sandbox. A missing bootstrap sandbox object is a
// hard failure so an unsafe browser process cannot be started accidentally.
if (!sandbox_info) return 2;
```

### 4.4 Pinning and supply chain

The Chromium distribution is **pinned** in
`Development/Chromium/chromium-version.json`:

```
CEF        156.0.35+gee5e2fa+chromium-156.0.8078.149
Chromium   156.0.8078.149
```

`Build/Get-CefDistribution.ps1` resolves the archive from the official CEF
index, verifies its size and its published SHA-1 checksum, and refuses to
install an archive that does not match. The build never compiles Chromium
from source, so a commit never costs hours of build time; the pinned archive
is cached between CI runs.

---

## 5. The application layer

### 5.1 Ownership

Everything that defines *browser behaviour* belongs to IE Reborn, not to
Chromium and not to the Windows shell:

| Concern | Owner | Implementation |
| --- | --- | --- |
| Tabs (create, close, select, history state) | IE Reborn | `ierb::app::Application` |
| Navigation rules (HTTPS-first, HSTS) | IE Reborn | `ierb::urlpolicy` |
| Favourites / bookmarks | IE Reborn | `ierb::app::Application` + `%USERPROFILE%\Favorites` |
| Downloads (state, history, resume/cancel) | IE Reborn | `Development/Downloads` |
| Extensions (CRX install, enable/disable) | IE Reborn | `ierb::extensions::Registry` + `ierb::extensions::UnpackCrx` + the add-on manager (the manager adds unpacked directories and installs CRX packages) |
| Themes (import, apply, export) | IE Reborn | `ierb::theme` |
| Profiles (per-profile cache, settings) | IE Reborn | `Development/Profiles` |
| DevTools policy (shortcuts, panels) | IE Reborn | `Development/DevTools` |
| The interface itself | IE Reborn | `Development/Browser/ierb_frame.cpp` |
| *Rendering a page* | Chromium | CEF / Blink / V8 |
| *The network stack* | Chromium | CEF |
| *The JavaScript engine* | V8 | CEF |
| *The DevTools frontend* | Chromium | CEF (`ShowDevTools`) |

### 5.2 The Blink/V8 probe — how "Blink really renders this" is proven

A screenshot would be a weak proof, and a user agent string is not proof
either. The proof of concept therefore runs a **probe inside the rendered
document**: a small script that the engine injects when the document has
finished loading. The script reads `navigator.userAgent`,
`document.readyState`, `CSS.supports('display','grid')`, the presence of
`Promise`/`Symbol`/`Map`, `WebAssembly` and the element count, and reports the
result back to the browser process through the document title, which the
engine delivers as a title change notification. The application layer parses
it, restores the page's own title, and publishes it in the observable session
state.

The probe can only succeed if the content area really is a Blink document
with a working V8 runtime: it *runs inside the page*. A page that reports
`Trident` in its user agent is explicitly flagged as a failure — the project
must never silently fall back to the legacy engine.

The probe is off by default (it borrows the document title for a moment) and
is enabled by `--poc`.

### 5.3 The observable session state

The application layer publishes its state to a JSON file
(`--session-file=<path>`):

```json
{"url":"https://example.com/","title":"Example Domain","state":"complete",
 "error":"","secure":true,"can_go_back":false,"can_go_forward":false,
 "tab_count":1,"active_tab":0,"load_time_ms":284,
 "engine":"Chromium (Blink/V8)","engine_version":"Chromium 156.0.8078.149",
 "probe_ok":true,"probe_user_agent":"Mozilla/5.0 … Chrome/156.0.0.0 …",
 "probe_ready_state":"complete","probe_protocol":"https:","probe_blink":true,
 "probe_not_trident":true,"probe_modern_css":true,"probe_modern_js":true,
 "probe_webassembly":true,"probe_node_count":17}
```

This is what makes the browser testable from the outside: the proof of concept
script starts the browser, drives it through an automation channel and then
asserts on this file.

---

## 6. Licensing and redistribution

### 6.1 The original archive

`Original/ie11.zip` contains Microsoft binaries. **Their redistribution rights
are not established.** The repository currently tracks the archive because it
was supplied for this project, but:

* the project does not link against it, does not ship it and does not need it
  at build or run time;
* before any public release, the owner has to decide whether to remove the
  archive from the repository, to keep it as a private reference, or to obtain
  the necessary permission. This is an explicit open decision, not something
  the code can settle.

The archive is verified byte for byte by `Build/Validate-SourceTree.ps1` so
that it can never be silently modified.

### 6.2 Chromium and CEF

Chromium is BSD-licensed with three practical obligations that IE Reborn
honours:

1. **Attribution** — the Chromium licence text must accompany any binary
   distribution of the browser. `libcef.dll` ships its own licence file, and
   the staging step copies it next to the binaries.
2. **Patent grant** — the Chromium licence includes a patent grant from Google
   and its contributors.
3. **Chromium "branding" rules** — a product that ships Chromium must not use
   the Chromium or Google logos and must call itself a "browser based on
   Chromium". IE Reborn uses its own name and its own icons, and states
   "Chromium (Blink/V8)" in the status bar and in the About box, which is
   both accurate and compliant.

CEF additionally requires that the CEF licence and the Chromium licence are
redistributed with the binaries. No CEF source is modified in this project;
only the documented embedding API is used.

### 6.3 The recreated interface

The interface is original work written for this project: Win32 window
classes, GDI painting, the tab geometry, the layout algorithm, the menus and
the dialogs. It contains no Microsoft code and no Microsoft resource files.
The icons under `Development/Interface/assets` are project artefacts, not
Microsoft artwork.

---

## 7. Engineering obstacles

| Obstacle | Impact | How it is handled |
| --- | --- | --- |
| The IE11 chrome was never designed to be recreated | The look has to be reproduced from documentation and memory, pixel by pixel | The chrome is drawn with GDI primitives that match the original metrics; the theme model makes the palette data, not code |
| Chromium's window model wants to own the top level window | The classic chrome would be lost | The browser is created with `no-startup-window`; the frame is a normal Win32 window and the renderer is a **child** window (`SetAsChild`), so the chrome stays ours |
| `document.title` is used as the probe channel | The page title flickers | The probe is off by default; when it is on, the original title is restored immediately, and the borrowed title never reaches the tab strip or the window title |
| Chromium extension APIs are asynchronous and versioned | Extension state is hard to observe | The application layer owns the *registry* (what is installed, what is enabled); the engine only receives the directories to load. CRX validation is done by the application layer, not by the engine |
| DevTools is a Chromium frontend | The user must not lose the IE identity | The DevTools window is a separate Chromium popup (`SetAsPopup`) with its own title bar; the IE frame is untouched |
| Multiple Chromium processes | Resource use, crash isolation | Chromium's own model; one renderer per tab group. A renderer crash no longer takes the browser down |
| The legacy look and the modern engine disagree about security UI | "Protected Mode: On" would be a lie | The status bar states the real engine and the real transport (`Not secure` when a page was not delivered over TLS). The classic wording is kept only where it is still true |
| Windows only | No macOS/Linux build | The application layer, the policy, the session format, the theme format and the extension registry are portable and are unit tested on every platform; only the interface and the engine adapter are Windows specific |
| A pinned binary distribution | A pinned Chromium is old by definition | The pin file is the single source of truth; updating it is a one-line change plus a rebuild. `Build/Check-CefApi.ps1` verifies that the whole SDK still provides the API surface the project uses, so an update fails loudly and early |

---

## 8. Realistic development requirements

The proof of concept is a working browser. Turning it into a product is a
different order of magnitude. An honest estimate for a small team:

| Area | Effort | Notes |
| --- | --- | --- |
| The proof of concept (this repository) | **done** | native frame, address bar, navigation buttons, Blink content, tabs, HTTPS-first policy, favourites, downloads, DevTools, CRX install, themes, observable session state, CI |
| Visual fidelity of the chrome | 2–4 weeks | per-pixel comparison against real IE11 screenshots; DPI awareness; high contrast; RTL |
| Favourites manager (import/export, tree, favourites bar editing) | 3–5 weeks | the current implementation reads the Windows `.url` shortcuts only |
| Download manager (real UI, resume, "ask where to save") | 2–3 weeks | the state machine exists; the UI does not |
| Extension manager (real CRX install, permissions, update) | 4–6 weeks | the registry is persisted (the enabled state of every extension survives a restart), the add-on manager can add, remove, enable and disable extensions and it installs a CRX package with the built in ZIP reader; the store, the permission UI and the update path do not exist |
| Theme manager (import, gallery, per-window) | 1–2 weeks | the format and the import/export exist |
| Profiles (UI, migration, isolation) | 2–3 weeks | the isolation exists; the UI does not |
| Site compatibility and web platform testing | ongoing | the engine's own compatibility, plus the classic chrome's own quirks (dialogs, `window.open`, ActiveX-free fallbacks) |
| Installer, update service, crash reporting | 4–8 weeks | |
| Security review and hardening | 4–6 weeks | the Chromium sandbox is inherited; the application layer needs an audit of its IPC surface (the automation channel must stay off by default) |
| Accessibility (UIA, high contrast, screen reader) | 4–8 weeks | the current frame is a classic Win32 window without full UIA support |

A realistic path to a usable, shippable browser is therefore **three to six
person-months** beyond the proof of concept, with the caveat that the largest
remaining risk is not engineering but *legal*: the redistribution status of
the original archive and the trade marks attached to the "Internet Explorer"
name and to the IE11 chrome.

**A note on the name.** "Internet Explorer" and the IE11 chrome are Microsoft
trademarks. A public release of a browser that reproduces the IE11 interface
under the IE name carries a real trade mark risk. The project therefore keeps
the technical goal (an authentic IE11-style interface) separate from the
naming decision, and the documentation and the About box describe what the
software is rather than claiming to be Microsoft software.

---

## 9. How this is verified

| Check | Where |
| --- | --- |
| The application layer, the policy, the themes, the session format and the CRX validation are unit tested | `Tests/unit/` — 93 cases, run on every commit, on every platform |
| The browser compiles for x64 and x86 with the pinned CEF SDK | `.github/workflows/windows-build.yml` |
| The Chromium distribution is downloaded, checksum-verified and unpacked | `.github/workflows/chromium-build.yml`, `Build/Get-CefDistribution.ps1` |
| The browser starts, loads a page and shuts down cleanly | `Build/Smoke-Test.ps1` |
| The browser shows an IE11-style window, loads a real HTTPS website with Blink/V8, and the navigation buttons and the tab system work | `Build/Poc-Test.ps1` |
| The original archive is unchanged and the tree is consistent | `Build/Validate-SourceTree.ps1` |

The proof of concept test is the important one for this document: it drives
the *shipping* binary from the outside and asserts on the observable session
state, so it verifies the whole chain — interface, application layer, engine
seam, Chromium, Blink, V8, network stack.

---

## 10. Explicit non-goals

* Replacing, patching or substituting `mshtml.dll` / Trident.
* Loading any part of the original `iexplore.exe` at run time.
* Shipping the original Microsoft binaries as part of the product.
* Using WebView2 or any other hosted-browser runtime as the content engine.
* Turning the project into a generic Chromium clone with an IE skin: the
  interface *is* the product, and it is an IE11 interface, not a Chrome one.
* Claiming that a change to `Original/` is acceptable — that directory is
  read-only for the project.
