# Test plan

## What runs automatically

| Workflow | Job | What it does | Needs Chromium? |
|---|---|---|---|
| `windows-tests.yml` | `Unit tests (no Chromium required)` | Validates the source tree, builds the portable libraries and the test runner, runs the 115 unit tests, and runs them again through CTest. | no |
| `windows-tests.yml` | `Chromium integration checks` | Downloads and verifies Chromium, builds the browser, checks the Chromium API surface, runs the browser host smoke test and runs the proof of concept. | yes |
| `windows-build.yml` | `Build x64`, `Build x86` | Downloads and verifies Chromium, builds the browser, stages the artifacts and uploads them. | yes |
| `chromium-build.yml` | `Acquire Chromium (windows64/32)` | Resolves the pinned revision from the official index, verifies the SHA-1 and the size, unpacks it and reports the engine contents. | downloads it |

The unit tests are deliberately free of Chromium and of Windows dependencies,
so they give a fast signal on every push and the same sources are also
compiled and run on the Linux development machine.

## Test results

| Suite | Cases | Result |
|---|---:|---|
| `UrlPolicy` | 27 | all pass |
| `Profiles` | 10 | all pass |
| `Downloads` | 12 | all pass |
| `DevTools` | 9 | all pass |
| `App` (the application layer) | 23 | all pass |
| `Session` (the observable state) | 6 | all pass |
| `Theme` (the browser themes) | 4 | all pass |
| `Extensions` (the registry and the packages) | 17 | all pass |
| `Zip` (the archive reader) | 7 | all pass |
| `ierb_unit_tests` (CTest) | 115 | all pass |

The same 115 cases are compiled and executed by
`Development/App/*.cpp`, `Development/Chromium/ierb_urlpolicy.cpp`,
`Development/Profiles/ierb_profiles.cpp`, `Development/Downloads/ierb_downloads.cpp`
and `Development/DevTools/ierb_devtools.cpp`
— the very same translation units that the browser links.

The proof of concept is the end to end part of the test plan: it starts the
built browser, drives it through the command file and through the window
message, and checks the frame, a real HTTPS page, the Blink/V8 probe, the
navigation buttons, the history and the tab system. It is described in
`Development/Documentation/PROOF_OF_CONCEPT.md`.

### Running them locally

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

On Windows:

```powershell
cmake -S . -B build/tests -A x64 -DIERB_BUILD_BROWSER=OFF
cmake --build build/tests --config Release --target IERebornTests
build\tests\tests\Release\IERebornTests.exe
```

The runner also accepts a filter and a listing mode:

```
IERebornTests --list
IERebornTests UrlPolicy
```

## What is covered

| Requirement from the brief | Covered by | Status |
|---|---|---|
| Application start-up | `Build/Smoke-Test.ps1` starts the browser host, checks it stays alive and shuts it down | automated |
| Browser shutdown and restart | `Build/Smoke-Test.ps1` | automated |
| Page rendering | The proof of concept loads a real HTTPS page and reads the rendered document | automated |
| JavaScript execution | The proof of concept probes ES2015 and WebAssembly *inside* the document | automated |
| Navigation | `UrlPolicy` covers the navigation decision; the proof of concept navigates, goes back and goes forward | automated |
| Tabs | The proof of concept opens a second tab and selects both tabs | automated |
| Downloads | `Downloads` covers the history, the state machine, the progress and the persistence | automated |
| Profiles | `Profiles` covers creation, listing, switching, isolation and removal | automated |
| Extensions | `Extensions` covers the registry, the CRX validation, the durable records and the unpacking of a package; `Zip` covers the archive reader | automated |
| Themes | `App` covers the import and the export | automated |
| DevTools | `DevTools` covers the shortcuts and the panel availability | automated |
| HTTPS navigation | `UrlPolicy` | automated |
| HTTP upgrades | `UrlPolicy` | automated |
| HSTS | `UrlPolicy` | automated |

## What still needs a human

These need a desktop session, so they are run by a person and not by CI:

1. Start the standalone browser (`Launch-IEReborn.vbs`) and confirm that the
   IE11-style chrome looks and behaves the way it should: the tab strip, the
   address bar, the navigation buttons, the favourites bar and the menus.
2. Open DevTools with F12 and with Ctrl+Shift+I and walk through the panels.
3. Load a page over plain HTTP and confirm that the status bar says
   "Not secure".
4. Load a page over HTTPS with an invalid certificate and confirm that the
   error is surfaced and not bypassed.
5. Download a file and use pause, resume and cancel.
6. Switch profiles and confirm that the data areas are separate.
7. Install an unpacked extension in the add-on manager, restart the browser
   and confirm that the extension is still installed and still enabled.
8. Install a CRX package in the add-on manager, confirm that it is unpacked
   and that a broken package is refused with a message.
9. Restart the browser and confirm that the settings, the download history and
   the extension list survive.

The legacy overlay path needs the original Internet Explorer, so it is
checked separately:

1. Install the add-in (`Enable-IEReborn.ps1`), start `iexplore.exe` and
   confirm that the authentic IE chrome is intact.
2. Confirm that the Chromium content appears in the tab area.

`Development/scripts/Test-IEReborn.ps1` checks the parts that can be checked
without a human.

## Passed, failed, skipped

The test runner prints an explicit summary:

```
tests selected : 115
passed         : 115
failed         : 0
skipped        : 0
RESULT: PASSED
```

A filter argument turns the non-selected tests into "skipped" rather than
hiding them, so a partial run is never reported as a full pass. The exit
code is 0 only when nothing failed.
