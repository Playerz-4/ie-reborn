# Internet Explorer Reborn — CEF bridge workspace

The goal is to keep the **real Internet Explorer 11 frame** (`iexplore.exe` /
`ieframe.dll`) and replace the rendered web content with **Chromium via CEF**
(`libcef.dll`), without modifying protected Windows binaries.

A WebView2 prototype was created during investigation and then **rejected** by the
user because it did not satisfy the "real IE frame + direct Chromium" requirement.
It is preserved under `Development/Rejected-WebView2/` for audit only and is not
built or installed.

## Layout

- `ie11.zip` — original downloaded archive, unchanged.
- `Original/ie11/` — extracted original archive (read-only reference).
- `Development/src/` — C++ BHO + CEF bridge source.
- `Development/cef/` — downloaded CEF binary distributions (x86/x64).
- `Development/build/` — build output.
- `Development/scripts/` — build, registration, test, recovery scripts.
- `Development/docs/` — investigation, design, status and limitations.

## Architecture (high level)

1. A per-user BHO loads inside each IE tab.
2. It locates that tab's `Internet Explorer_Server` window via
   `IServiceProvider -> SID_SShellBrowser -> IOleWindow`.
3. It creates a container child window over the Trident content area.
4. A separate, sandboxed CEF browser-host process (`IERebornBrowser.exe`, built from
   CEF's `bootstrap.exe` + our client DLL) reparents its Chromium HWND into that
   container. IE's address bar, tabs, history, favorites and toolbar remain authentic.
5. CEF handlers provide DevTools, downloads, unpacked extension loading, and classic
   Win32 dialogs for add-ons, downloads, profile and themes.
6. All registration is per-user and reversible; no Windows system binaries are
   replaced and the Chromium sandbox is not disabled.

See `Development/docs/ARCHITECTURE.md` and `Development/docs/LIMITATIONS.md`.

## Quick start

```powershell
# after Visual Studio 2022 C++ x86/x64 tools are installed
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Build.ps1
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Enable-IEReborn.ps1
& 'C:\Users\stum2017014310\IE-Reborn\Original\ie11\iexplore.exe' https://example.com
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Disable-IEReborn.ps1
```

Do not use the enable script until the build succeeds and you have read recovery docs.
