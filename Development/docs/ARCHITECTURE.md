# IE frame + CEF bridge architecture

## Chosen path

The user rejected a standalone IE-styled browser and WebView2. The selected design is:

> Original IE frame + out-of-process Chromium content bridge (BHO + CEF browser host).

This is an **experimental integration**, not a literal `mshtml.dll` replacement.
Trident remains loaded underneath the overlay; CEF/Blink renders the visible page.

## Why the CEF browser host is out-of-process

CEF's Windows sandbox requires sandbox hooks to be linked into the **main executable**.
A BHO is loaded inside Microsoft's signed `iexplore.exe`, which cannot be rebuilt or
modified. Therefore embedding CEF directly in the BHO would force the sandbox off,
which violates the security requirement.

Instead:

- the BHO owns only a native container window and IPC;
- `IERebornBrowser.exe` owns CEF, Chromium renderers, sandbox and downloads;
- its browser HWND is reparented into the IE tab container;
- no IE/Windows binary is patched.

## Process/window model

```
iexplore.exe (authentic IE chrome)
  TabWindowClass
    Shell DocObject View
      Internet Explorer_Server        <- Trident document (hidden under overlay)
      IERebornContainerClass          <- BHO-owned container HWND
        IERebornBrowser.exe CEF HWND  <- Blink/V8 renderer, cross-process child
```

The BHO obtains its tab window using the supported COM pattern used by IE add-ins:

```cpp
CComQIPtr<IServiceProvider> sp = m_spWebBrowser;
CComPtr<IOleWindow> ow;
sp->QueryService(SID_SShellBrowser, IID_IOleWindow, (void**)&ow);
ow->GetWindow(&hwndTab);
```

IE still navigates the URL, so address bar, tabs, favorites bar, menu, status bar and
history remain genuine IE components. The overlay covers only the content area.

## IPC

`WM_COPYDATA` only; payloads are fixed-size Unicode text or a `RECT`:

| Message | Direction | Payload |
|---|---|---|
| `IERB_HOST_READY` | host → BHO | message-only HWND as hex text |
| `IERB_NAVIGATE` | BHO → host | Unicode URL |
| `IERB_RESIZE` | BHO → host | client `RECT` |
| `IERB_SETFOCUS` | BHO → host | none |
| `IERB_TITLE` | host → BHO | document title |
| `IERB_LOADSTATE` | host → BHO | loading/error text |
| `IERB_DOWNLOAD` | host → BHO | download record JSON |
| `IERB_COMMAND` | BHO → host | devtools/addons/downloads/profile/themes command |

Large IPC payloads are not implemented. Text is truncated to 4095 characters.

## Sandbox

- CEF 156 does not ship `cef_sandbox.lib` for third-party linking. It ships
  `bootstrap.exe`, which initializes the sandbox in the main executable.
- `IERebornBrowser.exe` is a copy of that bootstrap; it loads our
  `IERebornBrowser.dll` and passes its `sandbox_info` into `CefExecuteProcess` and
  `CefInitialize`.
- The client DLL dynamically loads `libcef.dll` with `CefScopedLibraryLoader` and
  the bootstrap-provided `cef_version_info_t`.
- `no_sandbox` stays 0 and `browser_subprocess_path` is never set.
- If sandbox initialization is unavailable, startup fails instead of falling back
  to an unsafe browser process.

## Registration

Per-user only:

- `HKCU\Software\Classes\CLSID\{BHO}\InprocServer32`
- `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Browser Helper Objects\{BHO}`
- `HKCU\Software\Microsoft\Internet Explorer\Extensions\{DOWNLOADS}`
- `HKCU\Software\Microsoft\Internet Explorer\Extensions\{ADDONS}`
- `HKCU\Software\Microsoft\Internet Explorer\Extensions\{PROFILE}`
- `HKCU\Software\Microsoft\Internet Explorer\Extensions\{THEMES}`

The 32-bit `Wow6432Node` equivalents are written as well.

Disable removes only those keys. No Edge deletion, no security disabling, no
protected component replacement.

## Build artifacts

- `IERebornBHO.dll` (x86 and x64) — BHO + container window + IPC + toolbar commands.
- `IERebornBrowser.dll` (x86 and x64) — CEF client implementation.
- `IERebornBrowser.exe` (x86 and x64) — renamed CEF `bootstrap.exe`, sandboxed.
- CEF runtime files copied per architecture.
- `scripts/Enable-IEReborn.ps1`, `Disable-IEReborn.ps1`, `Install-Crx.ps1`.
