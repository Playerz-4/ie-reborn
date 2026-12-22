# Test plan

## What runs automatically

| Workflow | Job | What it does | Needs Chromium? |
|---|---|---|---|
| `windows-tests.yml` | `Unit tests (no Chromium required)` | Validates the source tree, builds the portable libraries and the test runner, runs the 58 unit tests, and runs them again through CTest. | no |
| `windows-tests.yml` | `Chromium integration checks` | Downloads and verifies Chromium, builds the browser, checks the Chromium API surface and runs the browser host smoke test. | yes |
| `windows-build.yml` | `Build x64`, `Build x86` | Downloads and verifies Chromium, builds the browser, stages the artifacts and uploads them. | yes |
| `chromium-build.yml` | `Acquire Chromium (windows64/32)` | Resolves the pinned revision from the official index, verifies the SHA-1 and the size, unpacks it and reports the engine contents. | downloads it |

The unit tests are deliberately free of Chromium and of Windows dependencies,
so they give a fast signal on every push and the same sources are also
compiled and run on the Linux development machine.

## Test results

| Suite | Cases | Result |
|---|---:|---|
| `UrlPolicy` | 27 | all pass |
| `Profiles` | 8 | all pass |
| `Downloads` | 11 | all pass |
| `DevTools` | 8 | all pass |
| `ierb_unit_tests` (CTest) | 58 | all pass |

The same 58 cases are compiled and executed by
`Development/Chromium/ierb_urlpolicy.cpp`, `Development/Profiles/ierb_profiles.cpp`,
`Development/Downloads/ierb_downloads.cpp` and `Development/DevTools/ierb_devtools.cpp`
— the very same translation units that the browser links.

The last green CI run was `51024601777` (Windows Tests): the unit test job
passed, and the Chromium integration job passed its download and
verification, its build, its API surface check and its smoke test of the
browser host. The matching build run `51024601780` produced the
`IEReborn-x64` and `IEReborn-x86` artifacts.

### Running them locally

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
| Page rendering | — | **manual** |
| JavaScript execution | — | **manual** |
| Navigation | `UrlPolicy` covers the navigation decision; the end to end navigation is manual | partly automated |
| Downloads | `Downloads` covers the history, the state machine, the progress and the persistence | automated |
| Profiles | `Profiles` covers creation, listing, switching, isolation and removal | automated |
| Extensions | `Development/Extensions/Install-Crx.ps1` validates a CRX | **manual** |
| Themes | — | **manual** |
| DevTools | `DevTools` covers the shortcuts and the panel availability | automated |
| HTTPS navigation | `UrlPolicy` | automated |
| HTTP upgrades | `UrlPolicy` | automated |
| HSTS | `UrlPolicy` | automated |

## What still needs a human

These need a desktop session with Internet Explorer installed, so they are
run by a person and not by CI:

1. Install the build (`Enable-IEReborn.ps1`), start `iexplore.exe` and confirm
   that the authentic IE chrome is intact.
2. Confirm that the Chromium content appears in the tab area.
3. Open DevTools with F12 and with Ctrl+Shift+I and walk through the panels.
4. Load a page over plain HTTP and confirm that the status bar says
   "Not secure".
5. Load a page over HTTPS with an invalid certificate and confirm that the
   error is surfaced and not bypassed.
6. Download a file and use pause, resume and cancel.
7. Switch profiles and confirm that the data areas are separate.
8. Install a CRX and confirm that it loads.
9. Restart the browser and confirm that the settings, the download history and
   the extension list survive.

`Development/scripts/Test-IEReborn.ps1` checks the parts that can be checked
without a human.

## Passed, failed, skipped

The test runner prints an explicit summary:

```
tests selected : 58
passed         : 58
failed         : 0
skipped        : 0
RESULT: PASSED
```

A filter argument turns the non-selected tests into "skipped" rather than
hiding them, so a partial run is never reported as a full pass. The exit
code is 0 only when nothing failed.
