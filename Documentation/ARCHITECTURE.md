# IE Reborn architecture

This document records what the original Internet Explorer 11 files actually
are, what that means for a Chromium integration, and which components of the
original browser are kept and which are replaced.

Everything below was verified against the binaries in `Original/ie11/` with
`Development/scripts/inspect-pe.py` (a read-only PE parser) and against the
Chromium SDK that the CI downloads and verifies.

---

## 1. What the original archive really contains

The archive downloaded from the FileGarden link holds the Internet Explorer 11
**bootstrap and support executables**, not the browser engine.

| File | Size | Architecture | Role |
|---|---:|---|---|
| `iexplore.exe` | 846,280 | x64 | The browser bootstrap. Loads the real engine. |
| `IEShims.dll` | 434,176 | x64 | Application Compatibility redirector. |
| `iediagcmd.exe` | 540,672 | x64 | Managed (.NET) diagnostics tool. |
| `ieinstal.exe` | 331,776 | x64 | Installer helper. |
| `ielowutil.exe` | 245,760 | x64 | Low-integrity helper (cookie access). |
| `ExtExport.exe` | 81,920 | x64 | Extension export helper. |
| `hmmapi.dll` | 73,728 | x64 | MAPI / `mailto:` protocol handler. |
| `images/bing.ico` | 5,430 | — | Interface icon resource. |
| `SIGNUP/install.ins` | 452 | — | Branding and setup metadata. |
| `*/ *.mui` | ~2–6 KB each | — | Localised UI strings for the executables. |

**`ieframe.dll` and `mshtml.dll` are not in the archive.** They are Windows
component-store components (`WinSxS`). This is the single most important
fact for the integration design, and it is confirmed by the import tables:

`iexplore.exe` imports only `KERNEL32`, `USER32`, `ADVAPI32`, `msvcrt`,
three `api-ms-win-downlevel-*` API sets and **`iertutil.dll`** (by ordinal).
It does **not** import `ieframe.dll`, `mshtml.dll`, `urlmon.dll` or
`wininet.dll`. `DelayLoadFailureHook` and `ResolveDelayLoadedAPI` in its
imports show that it resolves the engine dynamically at run time.

`iexplore.exe` was linked with MSVC 14.38 (Visual Studio 2022 17.8) and has
`DllCharacteristics = 0xC160` (dynamic base, high entropy VA, NX compatible,
terminal server aware, control flow guard). Every binary in the archive is
**x64 only** — there is no 32-bit copy, so a browser add-in still has to be
built for both architectures.

### The URLMon and WININET dependencies the brief asks about

These are real and they are in the archive:

* `hmmapi.dll` imports **`urlmon.dll!CreateUriFromMultiByteString`** and
  `WININET.dll!GetUrlCacheConfigInfoA`, and exports `MailToProtocolHandler`
  and `OpenInboxHandler`.
* `ieinstal.exe` imports **`urlmon.dll`**: `CompatFlagsFromClsid`, `Extract`,
  `CoInternetCreateSecurityManager`, `CoInternetSetFeatureEnabled` plus
  ordinals 519 and 107. It also imports `WINTRUST.dll` (Authenticode
  catalogue verification) and `AUTHZ.dll` (access control).
* `ielowutil.exe` imports `WININET.dll!InternetGetCookieExW` and
  `InternetSetCookieExW` — the low-integrity cookie helper.
* `IEShims.dll` exports `AcRedirNotify`, `AcRedirSetEnabled` and
  `IEShims_Initialize`: the URL redirection layer for legacy applications.

So the original stack is: `urlmon.dll` for URL parsing and the security
manager, `wininet.dll` for the legacy network stack, `mshtml.dll` for Trident,
and `ieframe.dll` for the chrome.

---

## 2. Why "replace Trident inside iexplore.exe" is impossible

Replacing the rendering engine by swapping a DLL is not an option, for four
independent reasons:

1. **The engine is not in the archive.** `ieframe.dll` (≈ 7.4 MB) and
   `mshtml.dll` (≈ 24 MB) live in the Windows component store. They are
   protected by Windows Component Based Servicing and by Authenticode.
   Modifying them breaks the signature, breaks the component store and breaks
   Windows Update and Servicing. The brief forbids modifying protected
   Windows system files, and so does this project.

2. **`iexplore.exe` is a bootstrapper.** It does not contain the browser. It
   resolves the engine at run time through `iertutil.dll` ordinals and loads
   it from the side-by-side store. There is no "engine slot" inside the
   executable to fill with Blink.

3. **Trident is not a renderer that can be swapped for a renderer.** The
   frame, the history, the security zone manager, the script engine, the
   network stack, the extension host and the URL monikers are one integrated
   COM class hierarchy inside `mshtml.dll`. Blink is not a drop-in
   implementation of the `IHTMLDocument` / `IHTMLWindow` / `IServiceProvider`
   contract; there is no way to make Blink answer those interfaces without
   writing a compatibility layer the size of Trident itself.

4. **Blink needs its own process model.** Blink and V8 require a
   multi-process architecture with a sandboxed renderer, a GPU process and a
   network service. `iexplore.exe` is a single, signed, non-rebuildable
   process that cannot host that.

### The integration that *is* feasible

Keep the authentic Internet Explorer frame and replace the *content* with
Chromium:

```
iexplore.exe  (Microsoft, signed, untouched)
  TabWindowClass
    Shell DocObject View
      Internet Explorer_Server       <- Trident document (still there, hidden)
      IERebornContainerClass         <- add-in owned container HWND
        IERebornBrowser.exe          <- Chromium browser process (CEF)
          Blink / V8 / Chromium network stack
```

* The **add-in** (`Development/AddIn/`) is a per-user Browser Helper Object.
  It finds the tab window through the supported COM path
  (`IServiceProvider` → `SID_SShellBrowser` → `IOleWindow`), creates a child
  container over the Trident area and reparents the Chromium browser HWND
  into it.
* The **browser host** (`Development/Browser/`) is a separate, sandboxed
  Chromium process. It owns Blink, V8, the network stack, the download
  manager and the DevTools frontend.
* The original IE chrome — tabs, address bar, favourites, menus, status bar,
  icon set, classic Windows integration — is **Microsoft's own code** and
  keeps working, because it never changes.

Everything the browser does that is *not* the IE frame is reimplemented on
top of Chromium: rendering, JavaScript, networking, downloads, DevTools,
extensions and the HTTPS-first policy.

### Why the Chromium host is a separate process

The Chromium Embedded Framework initialises its Windows sandbox in the main
executable. A Browser Helper Object is loaded inside Microsoft's signed
`iexplore.exe`, which cannot be rebuilt. Embedding CEF in the add-in would
force `no_sandbox` on, which the brief forbids. Therefore:

* the add-in owns only a native container window and `WM_COPYDATA` IPC;
* `IERebornBrowser.exe` is a copy of the CEF `bootstrap.exe`, so the sandbox
  is initialised in the main executable as the engine requires;
* the add-in passes the browser HWND back over IPC and the Chromium window is
  reparented into the IE tab container;
* `no_sandbox` stays `0` and `browser_subprocess_path` is never set. If the
  sandbox object is missing, start-up fails rather than falling back to an
  unsafe browser process.

### What is replaced and what is kept

| Original component | Decision | Reason |
|---|---|---|
| `iexplore.exe` frame, tabs, toolbar, address bar, favourites, menus, status bar | **Kept** | It is the original identity. It is Microsoft's signed code and cannot be replaced. |
| `ieframe.dll` | **Kept** | Windows component. Provides the chrome. |
| `mshtml.dll` (Trident) | **Kept but hidden** | Windows component. It still runs underneath the overlay; Blink draws on top. |
| `urlmon.dll` URL parsing | **Reimplemented** | Chromium has its own URL parser (`GURL`), used for every navigation. |
| `wininet.dll` network stack | **Replaced** | Chromium's network stack handles every request. |
| `hmmapi.dll` `mailto:` | **Not integrated** | The browser keeps the OS handler for `mailto:` through the shell. |
| `IEShims.dll` redirects | **Not integrated** | Legacy application redirection is an OS feature and stays the OS's job. |
| `ExtExport.exe` | **Replaced** | Chromium's own extension loader handles extensions. |
| `ielowutil.exe` | **Replaced** | Chromium's own cookie and network service handle this. |
| MUI string resources | **Kept as reference** | Used to match the original interface wording. |

---

## 3. Process and module map

```
Internet Explorer (iexplore.exe, Microsoft, untouched)
  └─ loads IERebornBHO.dll  (per-user add-in, Development/AddIn)
       ├─ creates IERebornContainerClass window over the Trident area
       ├─ launches IERebornBrowser.exe  (sandboxed Chromium host)
       │    ├─ IERebornBrowser.dll  (CEF client, Development/Browser)
       │    │    ├─ Chromium renderer processes (Blink + V8)
       │    │    ├─ Chromium network service
       │    │    ├─ Chromium GPU process
       │    │    └─ DevTools frontend (Chromium's own)
       │    ├─ libcef.dll
       │    └─ Chromium sandbox (initialised by bootstrap.exe)
       └─ WM_COPYDATA IPC between the two
```

### IPC

`WM_COPYDATA` only. Payloads are fixed-size Unicode text or a `RECT`.

| Message | Direction | Payload |
|---|---|---|
| `IERB_HOST_READY` | host → add-in | message-only HWND as hex text |
| `IERB_NAVIGATE` | add-in → host | Unicode URL |
| `IERB_RESIZE` | add-in → host | client `RECT` |
| `IERB_SETFOCUS` | add-in → host | none |
| `IERB_COMMAND` | add-in → host | DevTools / add-ons / downloads / profile / theme command |
| `IERB_TITLE` | host → add-in | document title |
| `IERB_LOADSTATE` | host → add-in | loading or error text |
| `IERB_DOWNLOAD` | host → add-in | download record |

Text is truncated to 4095 characters. Large payloads are not implemented.

---

## 4. Source layout

| Path | Contents |
|---|---|
| `Development/AddIn/` | The Browser Helper Object that loads inside `iexplore.exe`. |
| `Development/Browser/` | The CEF host, the native frame and the IPC. |
| `Development/Chromium/` | The portable navigation / transport-security policy and the pinned Chromium revision. |
| `Development/Common/` | Shared configuration, GUIDs and Win32 helpers. |
| `Development/DevTools/` | DevTools shortcut and panel policy. |
| `Development/Downloads/` | Downloads manager and history format. |
| `Development/Extensions/` | CRX validation and installation. |
| `Development/Interface/` | Dialogs and interface assets. |
| `Development/Profiles/` | Local profiles with isolated data areas. |
| `Development/Rejected-WebView2/` | The rejected WebView2 prototype, kept for audit only. It is never built or installed. |

`Development/Chromium`, `Profiles`, `Downloads` and `DevTools` are free of
Windows and Chromium headers on purpose: the code that ships is the code the
unit tests exercise.

---

## 5. Security posture

* No Windows system file is modified. No protected component is replaced.
* All registration is per-user (`HKCU`) and reversible with
  `Development/scripts/Disable-IEReborn.ps1`.
* The Chromium sandbox stays enabled; the browser refuses to start without a
  sandbox object.
* Certificate errors are never bypassed: the policy module has no "ignore"
  value, and the host does not override
  `CefRequestHandler::OnCertificateError`, so Chromium's default behaviour of
  surfacing the error applies.
* Navigation is HTTPS-first. See `Documentation/HTTPS_POLICY.md`.
* Passwords and authentication tokens are never read or extracted.

---

## 6. Known limitations

See `Documentation/LIMITATIONS.md` for the full list.
