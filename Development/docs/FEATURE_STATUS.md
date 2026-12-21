# Feature status (honest, test-driven)

Legend:
- `Implemented` — code exists **and** has been built and exercised in this workspace.
- `Code written — untested` — source/scripts exist but no successful build/runtime test yet.
- `Partial` — code exists with known gaps.
- `Unfinished` — not implemented; no fake UI is presented as working.

| Area | Status | Notes |
|---|---|---|
| Original archive extracted/inspected | Implemented | See `ORIGINAL_FILES.md`. Archive unchanged. |
| Authentic IE frame/tabs/address bar/toolbar | Implemented | Provided by original `iexplore.exe` / `ieframe.dll`. |
| BHO container + HWND discovery | Code written — untested | `ierb_bho.cpp`; build pending VS C++ toolchain. |
| Out-of-process CEF browser host | Code written — untested | Bootstrap DLL + `CefScopedLibraryLoader`; sandbox not disabled. |
| Blink/V8 rendering | Code written — untested | CEF 156 runtime staged, not yet launched. |
| Chromium sandbox | Code written — untested | Uses CEF `bootstrap.exe` sandbox path; verify with logs/test. |
| F12 / Ctrl+Shift+I DevTools | Code written — untested | `CefKeyboardHandler` + `ShowDevTools`. |
| DevTools panels | Unverified | CEF frontend supplies panels; Lighthouse not bundled. |
| Lighthouse | Unfinished | Do not claim. |
| CRX2/CRX3 validation + unpack | Code written — untested | `Install-Crx.ps1`; rejects malformed/zip-slip packages. |
| Unpacked extension loading | Code written — untested | `--load-extension` from `extensions.txt`. |
| Extension enable/disable/remove UI | Partial | Add-ons dialog edits paths; no Chrome parity. |
| Manifest V3 content scripts/background | Unverified | Depends on CEF 156 per-extension support. |
| Extension toolbar buttons inside IE | Unfinished | No fake buttons created. |
| Chrome theme API translation | Unfinished | IE frame is not skinnable through Chrome theme APIs. |
| Theme management dialog | Code written — untested | Classic Win32 dialog; classic/light/dark/custom accent. |
| Windows local profile display | Code written — untested | `GetUserNameW`; no credentials/tokens, no Microsoft sign-in. |
| Local browser profiles | Code written — untested | CEF cache path per profile; restart to switch. |
| Downloads manager | Code written — untested | JSONL history + classic dialog. |
| Pause/resume/cancel downloads | Code written — untested | Only while CEF callback is alive. |
| Add-ons menu/toolbar buttons | Code written — untested | Per-user reversible IE extension buttons with real icons. |
| Pin/unpin/reorder | Unfinished | IE toolbar customization is user-controlled; no fake pin UI. |
| Safe reversible enable/disable | Code written — untested | Per-user scripts + registry backups. |
| Installer/CLI scripts | Code written — untested | `Build.ps1`, `Enable/Disable/Test/Install-Crx.ps1`. |

No feature will be marked `Implemented` until a successful build and test log exists.
CMake 4.4.4 is installed; Visual Studio C++ tools are still required.
