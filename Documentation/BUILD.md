# Building IE Reborn

## What you need

* **Windows 10 or 11** with **Visual Studio 2022** and the *Desktop
  development with C++* workload:
  * MSVC v143 x64 and x86 build tools
  * a Windows 10/11 SDK
  * **C++ ATL for x64 and x86** (the IE add-in needs ATL)
  * *C++ CMake tools for Windows* (or a separate CMake 3.21+)
* **7-Zip** (used to unpack the Chromium distribution; the GitHub runners
  already have it)
* PowerShell 5.1 or later

Nothing else is needed: the Chromium distribution is downloaded and verified
automatically.

## Building on Windows

```powershell
git clone https://github.com/Playerz-4/ie-reborn.git
cd ie-reborn

# Builds x64 and x86, downloads and verifies Chromium, and runs the tests.
powershell -ExecutionPolicy Bypass -File .\Build\Build.ps1
```

Options:

```powershell
# One architecture only
powershell -ExecutionPolicy Bypass -File .\Build\Build.ps1 -Architecture x64
powershell -ExecutionPolicy Bypass -File .\Build\Build.ps1 -Architecture x86

# Do not download Chromium; fail if it is not present
powershell -ExecutionPolicy Bypass -File .\Build\Build.ps1 -SkipDownload
```

The output is staged in:

```
Development/build/stage/x64/
  IERebornBHO.dll        the IE add-in
  IERebornBrowser.dll    the Chromium browser host
  IERebornBrowser.exe    a copy of the CEF bootstrap executable (sandboxed)
  libcef.dll, *.pak, locales\...
Development/build/stage/x86/   the same for 32 bit
```

## Building on GitHub Actions

Three workflows do the work; none of them needs a local machine.

| Workflow | When it runs | What it produces |
|---|---|---|
| `windows-build.yml` | on push to `main` and on pull requests | the `IEReborn-x64` and `IEReborn-x86` artifacts |
| `windows-tests.yml` | on push to `main` and on pull requests | the unit test report, and the Chromium integration checks |
| `chromium-build.yml` | when the Chromium pin changes | the verified Chromium distribution and its metadata |

All of them can also be started by hand from the *Actions* tab
(*Run workflow*).

The Chromium dependency is resolved from the official index
(`https://cef-builds.spotifycdn.com/index.json`), so the exact archive name
and the SHA-1 checksum come from Microsoft rather than being guessed. A
mismatch is a hard failure and nothing unverified is ever unpacked.

## The Chromium pin

`Development/Chromium/chromium-version.json`:

```json
{
  "cef_version": "156.0.35+gee5e2fa+chromium-156.0.8078.149",
  "chromium_version": "156.0.8078.149",
  "distribution": "standard"
}
```

Changing the pin requires a full rebuild of both architectures. The
`chromium-build.yml` workflow is the place to validate a new pin: it
resolves the archive, verifies the checksum and reports the engine contents
without building anything.

### The CEF 156 layout

For reference, the pinned distribution unpacks to:

```
bazel/  cmake/  Debug/  include/  libcef_dll/  Release/  Resources/  tests/
.bazelrc  .bazelversion  BUILD.bazel  cef_paths.gypi  cef_paths2.gypi
CMakeLists.txt  CREDITS.html  Doxyfile  LICENSE.txt  MODULE.bazel
README.md  README.txt  WORKSPACE
```

Note that there is **no** `libcef_dll_wrapper` directory: the C++ wrapper
source lives inside `libcef_dll`, and the `find_package(CEF)` module is in
`cmake`. CEF 156 also ships Bazel build files, because Bazel is becoming its
primary build system; this project uses its CMake support.

## Running the tests

```powershell
cmake -S . -B build/tests -A x64 -DIERB_BUILD_BROWSER=OFF
cmake --build build/tests --config Release --target IERebornTests
build\tests\tests\Release\IERebornTests.exe
```

`ctest --test-dir build/tests -C Release --output-on-failure` runs the same
tests through CTest.

The portable libraries and the test runner do not need Chromium, so this
build is fast and works on any platform. See `Documentation/TEST_PLAN.md`.

## Installing the result

Read `Documentation/RECOVERY.md` first.

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Enable-IEReborn.ps1
& "$env:LOCALAPPDATA\IE-Reborn\iexplore.exe" https://example.com
```

To undo:

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Disable-IEReborn.ps1
```

All registration is per-user (`HKCU`) and fully reversible. No Windows
system file is modified and no security setting is changed.

## Manual CMake configuration

```powershell
cmake -S . -B build/x64 -A x64 `
  -DCEF_ROOT="$PWD\Development\cef\windows64" `
  -DUSE_SANDBOX=ON `
  -DCMAKE_BUILD_TYPE=Release
cmake --build build/x64 --config Release --target IERebornBHO IERebornBrowser
```

Useful options:

| Option | Default | Meaning |
|---|---|---|
| `IERB_BUILD_BROWSER` | `ON` | Build the browser components. `OFF` builds only the portable libraries and the tests, and needs no Chromium. |
| `IERB_BUILD_TESTS` | `ON` | Build the unit test runner. |
| `CEF_ROOT` | — | Path of the unpacked Chromium distribution. Required when `IERB_BUILD_BROWSER=ON`. |
| `USE_SANDBOX` | `OFF` | Set the Chromium sandbox ACLs on the browser executable. The CI always builds with `USE_SANDBOX=ON`. |

## Notes

* The build uses the **static C runtime**, because the Chromium Embedded
  Framework is built against it. `CMAKE_MSVC_RUNTIME_LIBRARY` is set for
  every target so that the portable libraries, the browser components and the
  test runner all agree.
* The binaries are not code signed in this workspace. Windows SmartScreen
  will warn on a real machine; signing is required for distribution.
* Do not replace `libcef.dll` with a different CEF version. The pin in
  `chromium-version.json` and the library must match.
