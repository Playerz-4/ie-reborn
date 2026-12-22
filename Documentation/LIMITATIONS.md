# Architectural limitations (read before evaluating the build)

## 1. This is not a patched `mshtml.dll`

The original IE11 executable and `ieframe.dll` / `mshtml.dll` are signed, protected
Windows components. Replacing the engine is not a DLL swap: the frame, history,
security manager, script engine, network stack, DevTools, extension host and URL
monikers are tightly integrated. Patching those binaries would break Authenticode
and Windows protections and is out of scope.

IE Reborn keeps the real IE frame and overlays content rendered by CEF/Chromium in a
separate process. Trident still exists underneath the overlay. This is an
**experimental integration**, not a literal Trident-to-Blink binary replacement.

## 2. Why CEF runs out of process

CEF's Windows sandbox requires sandbox initialization in the main executable. A BHO
loads inside Microsoft's signed `iexplore.exe`, which cannot be rebuilt. Embedding CEF
directly in the BHO would require `no-sandbox`, which is rejected. Therefore:

- the BHO only owns a container HWND and WM_COPYDATA IPC;
- `IERebornBrowser.exe` is a copy of CEF's `bootstrap.exe`, which loads
  `IERebornBrowser.dll` and initializes the sandbox;
- the Chromium browser HWND is reparented into the IE tab container.

## 3. Extensions

CEF does not expose Chrome's full extension management UI. IE Reborn supports:

- unpacked extension directories via `--load-extension`;
- CRX2/CRX3 header validation and unpacking via `Install-Crx.ps1`;
- Manifest V2/V3 subset behavior provided by CEF 156;
- persistence of enabled extension paths in `%LOCALAPPDATA%\IE-Reborn\extensions.txt`.

Not implemented / not guaranteed:

- Chrome Web Store install and auto-update;
- a browser-action toolbar strip inside IE chrome;
- full enable/disable/permissions UI equivalent to `chrome://extensions`;
- arbitrary extension API parity; each extension must be tested.

`Install-Crx.ps1` rejects malformed headers, non-`Cr24` packages, missing manifests and
zip-slip paths. It does not execute extension code during installation.

## 4. Themes

Themes are native dialog settings, not Chrome's `chrome://theme` API. The theme dialog
writes `theme` and `accent` values to the local profile. Because IE owns the frame,
only colors exposed by our own dialogs/controls can change. The default remains the
authentic IE11 appearance. A full browser-wide theme translation is unfinished.

## 5. Profile integration

The profile dialog uses `GetUserNameW` and local profile paths. It does not collect
Microsoft tokens, passwords, or browser credentials, and it does not sign the user
into Microsoft services. The CEF cache path is derived from the `profile` value in
`profile.txt`, but there is no profile-switching UI yet; changing that file requires
a browser restart. If Windows exposes a display name through supported APIs it may be
added later. Microsoft sign-in is explicitly marked as unused.

## 6. Downloads

Downloads are produced by CEF's download handler and stored as JSONL records in
`%LOCALAPPDATA%\IE-Reborn\downloads.jsonl`. Files are never auto-executed. The classic
dialog can open files, show them in Explorer, clear the list, and issue pause/resume/
cancel while the CEF callback is still alive. Once the host process exits, older
records are history only and cannot be resumed.

## 7. DevTools

F12 and Ctrl+Shift+I call `ShowDevTools`. Available panels depend on the CEF 156
DevTools frontend. Lighthouse is not bundled or verified.

## 8. IE frame constraints

- IE may show its own status text for shell-level navigation; CEF status messages are
  sent to the BHO but the final visual state depends on IE.
- Popups opened from Chromium content may appear as separate CEF windows rather than
  IE tabs.
- IE's back/forward buttons control IE's Trident history; CEF in-page history is not
  synchronized yet.
- Enhanced Protected Mode and IE's sandbox policy may prevent the BHO from loading or
  from creating child windows. This must be tested per machine.
- Toolbar buttons require manual customization in some IE profiles because IE only
  adds new buttons after toolbar reset/customization.

## 9. Safety boundary

Scripts only touch `HKCU`. No Edge deletion, no security disabling, no protected
component replacement, and no machine-wide policy changes. Recovery instructions are
in `RECOVERY.md`.
