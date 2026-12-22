# Internet Explorer Reborn

**Modern Chromium technology. Original Internet Explorer identity.**

IE Reborn is a native Windows browser that reproduces the classic Internet
Explorer 11 interface — the tab strip, the address bar, the navigation
buttons, the favourites bar, the menus and the status bar — and renders the
web with **Blink and V8 from a directly embedded Chromium content engine**.

```
IERebornBrowser.exe
  IEReborn application layer   <- tabs, navigation, favourites, downloads,
                                   extensions, themes, profiles, DevTools
    IERebornContainerClass     <- the native child window of the content
      libcef.dll               <- Chromium: Blink, V8, the network stack
```

Nothing in this project replaces, patches or substitutes `mshtml.dll`.
Trident is not loaded, not shimmed and not emulated: the original IE11
binaries in `Original/` are kept as an archive and as a design reference,
not as a part of the running application. No Windows system file is
modified, no protected component is replaced, and the Chromium sandbox stays
enabled.

The earlier *Browser Helper Object* path — rendering Chromium inside the
authentic `iexplore.exe` — still exists in `Development/AddIn/` as a separate,
optional experiment. It is not the shipping browser.

## Repository layout

| Path | Contents |
|---|---|
| `Original/` | The untouched IE11 archive and its extracted reference copy. |
| `Development/App/` | The portable application layer: tabs, navigation, favourites, downloads, extensions, themes, the session state and the ZIP reader. |
| `Development/AddIn/` | The Browser Helper Object that loads inside `iexplore.exe` (the legacy overlay path). |
| `Development/Browser/` | The Chromium browser host and the native IE11-style frame. |
| `Development/Chromium/` | The navigation / transport-security policy and the pinned Chromium revision. |
| `Development/Common/` | Shared configuration and GUIDs. |
| `Development/DevTools/` | DevTools shortcut and panel policy. |
| `Development/Downloads/` | The downloads manager. |
| `Development/Extensions/` | CRX validation and installation. |
| `Development/Interface/` | Dialogs and interface assets. |
| `Development/Profiles/` | Local browser profiles. |
| `Build/` | Build orchestration and the Chromium acquisition scripts. |
| `Tests/` | The unit test runner and its test cases. |
| `Development/Documentation/` | The current architecture and the proof of concept. |
| `Documentation/` | The earlier analysis: the original binaries, the overlay study, the policies. |
| `.github/workflows/` | `windows-build`, `windows-tests`, `chromium-build`. |

## What works today

* **A native IE11-style frame**: the tab strip, the address bar, the back,
  forward, stop and refresh buttons, the favourites bar, the menus and the
  status bar are the browser's own code.
* **Chromium renders the pages.** Blink and V8 come from the Chromium
  Embedded Framework, in a separate, sandboxed process.
* **An automated proof of concept** (`Build/Poc-Test.ps1`) drives the
  *shipping* binary from the outside and verifies that the frame exists,
  that a real HTTPS website loads, that the document is a Blink document with
  a working V8 runtime (modern CSS, ES2015 and WebAssembly are probed
  *inside* the page) and that navigation, history and the tab system work.
  The browser publishes what it did to a JSON file, so the test checks
  facts, not claims.
* The **HTTPS-first navigation policy** is implemented, unit tested and
  wired into the real navigation path: bare hosts default to `https://`,
  eligible `http://` navigations are upgraded before the request leaves the
  browser, loopback and private-range hosts keep plain HTTP so local
  development servers keep working, HSTS is honoured, certificate errors are
  never bypassed, and a page loaded over plain HTTP is labelled *Not secure*.
* **Local profiles** with isolated cache, download and extension areas.
* A **downloads manager** with a history, a state machine and persistence.
* An **extension manager**: the installed extensions are persisted together
  with their enabled state, and the add-on manager can add an unpacked
  folder, install a CRX package, remove, enable and disable them.  The
  browser unpacks a package itself, with its own ZIP reader.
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
g++ -std=c++17 -Wall -Wextra -O1 \
  -I Development/App -I Development/Chromium -I Development/Profiles \
  -I Development/Downloads -I Development/DevTools -I Tests/unit \
  Tests/unit/test_main.cpp Tests/unit/test_app.cpp Tests/unit/test_urlpolicy.cpp \
  Tests/unit/test_profiles.cpp Tests/unit/test_downloads.cpp Tests/unit/test_devtools.cpp \
  Tests/unit/test_extensions.cpp \
  Development/App/*.cpp Development/Chromium/ierb_urlpolicy.cpp \
  Development/Profiles/*.cpp Development/Downloads/*.cpp Development/DevTools/*.cpp \
  -o ierb_tests && ./ierb_tests
```

115 test cases, all passing. The same sources are compiled and run by the
`Windows Tests` workflow, which also runs the proof of concept against the
built browser.

See `Documentation/TEST_PLAN.md` and
`Development/Documentation/PROOF_OF_CONCEPT.md`.

## Running it

```powershell
# build and stage the standalone browser, then start it
powershell -ExecutionPolicy Bypass -File .\Build\Build.ps1 -Architecture x64
.\Launch-IEReborn.vbs https://example.com
```

The launcher only starts IE Reborn. It never invokes `iexplore.exe`, Edge or
any system or policy change.

The legacy overlay experiment is installed separately:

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
| `Development/Documentation/ARCHITECTURE.md` | The architecture that ships: the application layer, the content engine and what it costs. |
| `Development/Documentation/PROOF_OF_CONCEPT.md` | The proof of concept: what it verifies and how to run it. |
| `Documentation/ARCHITECTURE.md` | The earlier analysis of the original binaries and the overlay study. |
| `Documentation/ORIGINAL_FILES.md` | The file inventory and the PE analysis. |
| `Documentation/HTTPS_POLICY.md` | The HTTPS-first rules and where they are applied. |
| `Documentation/REPOSITORY.md` | The state of the repository and the CI history. |
| `Documentation/BUILD.md` | Building on Windows and in CI. |
| `Documentation/TEST_PLAN.md` | What is automated and what needs a human. |
| `Documentation/FEATURE_STATUS.md` | The honest status of every feature. |
| `Documentation/LIMITATIONS.md` | What does not work, and why. |
| `Documentation/RECOVERY.md` | How to undo the installation. |
| `CHANGELOG.md` | Every change. |
