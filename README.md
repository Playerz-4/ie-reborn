# Internet Explorer Reborn

**Modern Chromium technology. Original Internet Explorer identity.**

IE Reborn keeps the authentic Internet Explorer 11 frame — the real tabs,
address bar, favourites bar, menus, status bar and icon set, provided by
Microsoft's own signed `iexplore.exe` — and replaces the *content* with
Chromium: Blink, V8, the Chromium network stack and the Chromium DevTools.

```
iexplore.exe  (Microsoft, signed, untouched)
  Internet Explorer_Server       <- Trident, hidden under the overlay
  IERebornContainerClass         <- the add-in's window
    IERebornBrowser.exe          <- Chromium: Blink, V8, DevTools
```

No Windows system file is modified. No protected component is replaced. The
Chromium sandbox stays enabled. Everything is registered per user and is
fully reversible.

## Repository layout

| Path | Contents |
|---|---|
| `Original/` | The untouched IE11 archive and its extracted reference copy. |
| `Development/AddIn/` | The Browser Helper Object that loads inside `iexplore.exe`. |
| `Development/Browser/` | The Chromium browser host and the native frame. |
| `Development/Chromium/` | The navigation / transport-security policy and the pinned Chromium revision. |
| `Development/Common/` | Shared configuration and GUIDs. |
| `Development/DevTools/` | DevTools shortcut and panel policy. |
| `Development/Downloads/` | The downloads manager. |
| `Development/Extensions/` | CRX validation and installation. |
| `Development/Interface/` | Dialogs and interface assets. |
| `Development/Profiles/` | Local browser profiles. |
| `Build/` | Build orchestration and the Chromium acquisition scripts. |
| `Tests/` | The unit test runner and its test cases. |
| `Documentation/` | Architecture, policy, status and limitations. |
| `.github/workflows/` | `windows-build`, `windows-tests`, `chromium-build`. |

## What works today

* The **authentic IE frame** is preserved: the browser runs inside Microsoft's
  own `iexplore.exe` and its chrome is Microsoft's own code.
* **Chromium renders the pages.** Blink and V8 come from the Chromium
  Embedded Framework, in a separate, sandboxed process.
* The **HTTPS-first navigation policy** is implemented, unit tested and
  wired into the real navigation path: bare hosts default to `https://`,
  eligible `http://` navigations are upgraded before the request leaves the
  browser, loopback and private-range hosts keep plain HTTP so local
  development servers keep working, HSTS is honoured, certificate errors are
  never bypassed, and a page loaded over plain HTTP is labelled *Not secure*.
* **Local profiles** with isolated cache, download and extension areas.
* A **downloads manager** with a history, a state machine and persistence.
* **DevTools** through F12 and Ctrl+Shift+I.
* The **original files** are preserved, checksum-verified on every CI run and
  analysed with a read-only PE parser.

`Documentation/FEATURE_STATUS.md` is the honest, per feature status. Nothing
is claimed that has not been built or tested.

## Building

```powershell
# Windows, Visual Studio 2022 with the C++ ATL and CMake tools
powershell -ExecutionPolicy Bypass -File .\Build\Build.ps1
```

Or let GitHub Actions do it — the `Windows Build` workflow produces the
`IEReborn-x64` and `IEReborn-x86` artifacts.

See `Documentation/BUILD.md`.

## Running the tests

```bash
g++ -std=c++20 -Wall -Wextra -O1 \
  -I Development/Chromium -I Development/Profiles -I Development/Downloads \
  -I Development/DevTools -I Tests/unit \
  Tests/unit/test_main.cpp Tests/unit/test_urlpolicy.cpp Tests/unit/test_profiles.cpp \
  Tests/unit/test_downloads.cpp Tests/unit/test_devtools.cpp \
  Development/Chromium/ierb_urlpolicy.cpp Development/Profiles/ierb_profiles.cpp \
  Development/Downloads/ierb_downloads.cpp Development/DevTools/ierb_devtools.cpp \
  -o ierb_tests && ./ierb_tests
```

58 test cases, all passing. The same sources are compiled and run by the
`Windows Tests` workflow.

See `Documentation/TEST_PLAN.md`.

## Installing

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Enable-IEReborn.ps1
& "$env:LOCALAPPDATA\IE-Reborn\iexplore.exe" https://example.com

# and to undo
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Disable-IEReborn.ps1
```

Read `Documentation/RECOVERY.md` first.

## The Chromium dependency

The project uses the official prebuilt Chromium Embedded Framework, pinned by
version in `Development/Chromium/chromium-version.json`. The archive name and
its SHA-1 are resolved from the official CEF index and verified before the
archive is unpacked, so nothing unverified ever enters the build tree. A full
Chromium source build is never attempted: it needs hours and a very large
build machine, and the prebuilt distribution already contains Blink, V8, the
network stack and the DevTools frontend.

## The original Internet Explorer files

`Original/ie11.zip` is stored exactly as it was downloaded and is
checksum-verified on every CI run. `Original/ie11/` holds the extracted
reference copy and is not tracked by git. The analysis of what those files
actually are — and why replacing Trident inside `iexplore.exe` is
architecturally impossible — is in `Documentation/ARCHITECTURE.md` and
`Documentation/ORIGINAL_FILES.md`.

**Notice:** the archive contains Microsoft binaries without redistribution
rights and the repository is public. See `Original/README.md` for the options.

## Documentation

| Document | Subject |
|---|---|
| `Documentation/ARCHITECTURE.md` | The original architecture, the feasibility analysis and the design. |
| `Documentation/ORIGINAL_FILES.md` | The file inventory and the PE analysis. |
| `Documentation/HTTPS_POLICY.md` | The HTTPS-first rules and where they are applied. |
| `Documentation/REPOSITORY.md` | The state of the repository and the CI history. |
| `Documentation/BUILD.md` | Building on Windows and in CI. |
| `Documentation/TEST_PLAN.md` | What is automated and what needs a human. |
| `Documentation/FEATURE_STATUS.md` | The honest status of every feature. |
| `Documentation/LIMITATIONS.md` | What does not work, and why. |
| `Documentation/RECOVERY.md` | How to undo the installation. |
| `CHANGELOG.md` | Every change. |
