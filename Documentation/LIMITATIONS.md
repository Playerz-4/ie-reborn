# Architectural limitations

Read this before evaluating the build.

## 1. This is not a patched `mshtml.dll`

The original `iexplore.exe`, `ieframe.dll` and `mshtml.dll` are signed,
protected Windows components. Replacing the engine is not a DLL swap:

* `ieframe.dll` and `mshtml.dll` are not even part of the downloaded archive.
  They live in the Windows component store. The archive contains only the
  bootstrap (`iexplore.exe` imports `iertutil.dll` by ordinal and loads the
  engine at run time), so there is no engine slot to fill.
* The frame, the history, the security zone manager, the script engine, the
  network stack, the DevTools, the extension host and the URL monikers are one
  integrated COM hierarchy inside `mshtml.dll`. Blink does not implement the
  `IHTMLDocument` / `IHTMLWindow` / `IServiceProvider` contract.
* Blink and V8 need a multi-process architecture with a sandboxed renderer,
  a GPU process and a network service. A signed, non-rebuildable
  `iexplore.exe` cannot host that.

IE Reborn keeps the real IE frame and overlays content rendered by
Chromium in a separate process. Trident still exists underneath the overlay.
This is an **experimental integration**, not a literal Trident-to-Blink binary
replacement. The full reasoning is in `Documentation/ARCHITECTURE.md`.

## 2. Why the Chromium host runs out of process

The Chromium Embedded Framework initialises its Windows sandbox in the main
executable. A Browser Helper Object is loaded inside Microsoft's signed
`iexplore.exe`, which cannot be rebuilt. Embedding CEF in the add-in would
require `no_sandbox`, which is rejected. Therefore:

* the add-in owns only a container window and `WM_COPYDATA` IPC;
* `IERebornBrowser.exe` is a copy of the CEF `bootstrap.exe`, which loads
  `IERebornBrowser.dll` and initialises the sandbox;
* the Chromium browser window is reparented into the IE tab container;
* `no_sandbox` stays `0` and `browser_subprocess_path` is never set;
* if the sandbox object is missing, start-up fails rather than falling back
  to an unsafe browser process.

## 3. Extensions

The Chromium Embedded Framework does not expose Chrome's full extension
management interface. IE Reborn supports:

* unpacked extension directories through `--load-extension`;
* CRX2 and CRX3 header validation and unpacking through
  `Development/Extensions/Install-Crx.ps1`;
* the Manifest V2 and V3 subset that CEF 156 provides;
* persistence of the enabled extension paths in
  `%LOCALAPPDATA%\IE-Reborn\extensions.txt`.

Not implemented or not guaranteed:

* Chrome Web Store installation and automatic updates;
* a browser action toolbar strip inside the IE chrome;
* a full enable, disable and permissions interface equivalent to
  `chrome://extensions`;
* complete extension API parity. Every extension has to be tested.

`Install-Crx.ps1` rejects malformed headers, non-`Cr24` packages, missing
manifests and zip-slip paths. It does not execute extension code during the
installation.

## 4. Themes

A browser level theme changes the browser's **own** controls. The IE frame is
Microsoft code inside a Microsoft process, and an add-in cannot re-skin it
through a Chrome theme API. The default therefore remains the authentic IE11
appearance, and the theme dialog stores a theme and an accent colour that
apply to the browser's own dialogs and controls.

Not implemented: a full browser wide theme translation, theme previews and
the Chrome Web Store theme flow.

## 5. Profiles

The profile store gives each local profile its own cache, download and
extension directory, and supports switching. The Windows integration is
limited to `GetUserNameW` and the local profile paths.

* Microsoft sign-in is **not** implemented and is explicitly marked as
  unused.
* Passwords, cookies and authentication tokens are never read or extracted.
* The profile switch is applied by the browser host on start-up; the dialog
  still needs to drive it in the interface.

## 6. Downloads

Downloads are produced by the Chromium download handler and stored as JSON
lines records in `%LOCALAPPDATA%\IE-Reborn\downloads.jsonl`. Files are never
executed automatically. The classic dialog can open a file, show it in
Explorer, clear the list and issue pause, resume and cancel **while the
Chromium callback is still alive**. After the host process exits, older
records are history and can no longer be resumed.

## 7. DevTools

F12 and Ctrl+Shift+I open the DevTools. The panels come from the Chromium
frontend that the engine ships: Elements, Console, Sources, Network,
Performance, Memory and Application.

**Lighthouse is not available.** The Chromium Embedded Framework does not
bundle the Lighthouse auditing frontend. The panel is reported as
unavailable rather than advertised and then failing at run time.

## 8. The IE frame constraints

* IE shows its own status text for shell level navigation. The Chromium
  status messages reach the add-in, but the final visual state depends on
  IE.
* Popups opened from Chromium content may appear as separate Chromium
  windows rather than as IE tabs.
* IE's back and forward buttons control IE's Trident history. The history
  inside the Chromium content is not synchronised with it yet.
* Enhanced Protected Mode and the IE sandbox policy may prevent the add-in
  from loading or from creating child windows. This has to be tested per
  machine.
* Toolbar buttons are added by IE only after a toolbar reset or
  customisation in some IE profiles.
* Trident still runs underneath the overlay, so the memory cost of both
  engines is paid.

## 9. Safety boundary

* The scripts only touch `HKCU`. No Edge deletion, no security disabling, no
  protected component replacement and no machine wide policy change.
* No Windows system file is modified.
* The Chromium sandbox is not disabled.
* Certificate errors are never bypassed: the policy module has no "ignore"
  value and the host does not override
  `CefRequestHandler::OnCertificateError`.
* The recovery instructions are in `Documentation/RECOVERY.md`.

## 10. The original archive and redistribution

The archive in `Original/ie11.zip` contains Microsoft binaries. Microsoft has
not granted redistribution rights for them and the repository is public. See
`Original/README.md` for the options. This needs a decision from the
repository owner.
