# The connected repository

| | |
|---|---|
| Remote | `https://github.com/Playerz-4/ie-reborn.git` |
| Default branch | `main` |
| Visibility | **public** |
| Working branch for this work | `arena/d95955f7-ie-reborn` |
| Pull request | <https://github.com/Playerz-4/ie-reborn/pull/1> |

## History

The clone this work started from was a **shallow clone with a single
commit** (`f1beb0e6407448696d2158cf9f88016712bee80b`, "Use Alloy-style child
browsers inside native parent windows"). The GitHub repository itself has a
longer history, which the Actions tab shows: earlier runs titled "Make IE
Reborn a standalone IE11-style app with sandboxed CEF engine", "Fix CEF 156
browser creation and Win32 macro conflicts", "Always download latest
successful build during setup" and "Use Alloy-style child browsers inside
native parent windows".

Consequences for this work:

* The single local commit contains the whole tree, so a "diff against the
  previous implementation" is not available locally. The state of the code
  before this work was read file by file instead.
* The earlier successful CI runs prove that the CEF 156 download URL and the
  CMake configuration of the browser targets worked. This work rebuilt that
  infrastructure on the verified download path and added the missing
  workflows.

## What the previous implementation contained

| Area | State before this work |
|---|---|
| `Development/src/` | C++ sources: a Browser Helper Object, a CEF browser host, a native IE11-style frame, dialogs, configuration. About 2,750 lines. |
| `Development/CMakeLists.txt` | A working CMake build for the BHO and the browser host. |
| `Development/scripts/` | Build, enable, disable, setup, test and CRX installation PowerShell scripts. |
| `Development/docs/` | Architecture, limitations, feature status, recovery and test plan documents. |
| `Development/Rejected-WebView2/` | The rejected WebView2 prototype, kept for audit only. |
| `.github/workflows/build.yml` | One workflow that built x64 and x86 and uploaded the artifacts. |
| `ie11.zip` | The original archive at the repository root. |
| `Tests/` | **Did not exist.** No automated tests of any kind. |
| `Original/` | **Did not exist.** The archive was never extracted into a reference directory. |

## What was missing and is now addressed

1. **No tests.** There was no automated test at all, and every feature in the
   feature status document was honestly marked "code written — untested".
   There is now a unit test runner with 58 test cases, executed on every CI
   run.

2. **No source tree validation.** Nothing checked that the original archive
   was still the downloaded archive, that the layout was intact or that the
   Chromium SDK still provided the API the project uses. `Build/Validate-SourceTree.ps1`
   and `Build/Check-CefApi.ps1` do that now.

3. **The Chromium download was unverified.** The old workflow guessed the
   archive name and never checked a checksum. The archive name and the
   SHA-1 are now resolved from the official CEF index and verified before the
   archive is unpacked.

4. **No HTTPS-first policy.** The frame contained a naive `NormalizeUrl()`
   that prepended `https://` to anything it did not recognise and had no
   handling for loopback hosts, HSTS, HTTP upgrades or certificate policy.
   `Development/Chromium/ierb_urlpolicy.*` replaces it.

5. **The layout did not match the requested structure.** The sources were
   in a flat `Development/src/` directory. They now live in the directories
   that match their purpose.

## Branches and pull requests

* `main` — the trunk.
* `arena/d95955f7-ie-reborn` — the branch this work was made on.

All work is committed to the working branch and pushed to it. The pull
request is opened against `main`.

## Dependency pinning

| Dependency | Version | Where it is pinned |
|---|---|---|
| Chromium / CEF | `156.0.35+gee5e2fa+chromium-156.0.8078.149` | `Development/Chromium/chromium-version.json` |
| CEF archive name and SHA-1 | resolved from the official index at build time | `Build/Get-CefDistribution.ps1` |
| GitHub Actions | `windows-2022` runner, `actions/checkout@v4`, `actions/cache@v4`, `actions/upload-artifact@v4` | `.github/workflows/*.yml` |
| CMake | 3.21 or newer | `CMakeLists.txt` |
| C++ standard | C++20 | `CMakeLists.txt` |
| Visual Studio | v143 (VS 2022), Windows SDK, ATL | `Documentation/BUILD.md` |

No dependency is fetched from an unverified source. The Chromium archive is
downloaded only from `cef-builds.spotifycdn.com`, its name comes from the
official index, and its checksum is verified before it is used.

## Actions that ran before this work

| Run | Workflow | Result |
|---|---|---|
| 51010417769 | Build IE Reborn | success |
| 51009364687 | Build IE Reborn | success |
| 51008205965 | Build IE Reborn | success |
| 51007290323 | Build IE Reborn | failure |
| 51001642142 | Build IE Reborn | success |
| 51000629345 | Build IE Reborn | success |
| 51007584318 | Build IE Reborn | failure |
| 50864384318 | Build IE Reborn | failure |
| 50864369667 | Build IE Reborn | failure |
| 50863293119 | Build IE Reborn | failure |
| 50863276336 | Build IE Reborn | failure |
| 50862629905 | Build IE Reborn | failure |

## Actions that ran during this work

| Run | Workflow | Result | Problem found and fixed |
|---|---|---|---|
| 51015259661 / 51015259497 / 51015259471 | Tests / Build / Chromium | failure | The source tree validator compared the wrong paths and the CEF distribution check assumed a directory that CEF 156 does not ship. |
| 51015636959 / 51015636734 / 51015636861 | Tests / Build / Chromium | failure | The validator still used repository relative paths; the CEF check still looked for `libcef_dll_wrapper`. |
| 51015880702 / 51015880664 / 51015880625 | Tests / Build / Chromium | failure | The CEF 156 layout has no `libcef_dll_wrapper` directory: the wrapper now lives in `libcef_dll`. |
| 51016175878 / 51016175881 / 51016175905 | Tests / Build / Chromium | failure | The add-in did not link the navigation policy library. |
| 51016479145 / 51016479146 / 51016479100 | Tests / Build / Chromium | failure | The Chromium layout check used `resources` instead of `Resources`. |
| 51016856088 / 51016856149 / 51016856132 | Tests / Build / Chromium | **Chromium: success** | — |
| 51017275293 / 51017275214 / 51017275205 | Tests / Build / Chromium | failure | Runtime library mismatch between the portable libraries and the CEF targets. |
| 51017695050 / 51017695187 / 51017695011 | Tests / Build / Chromium | failure | Runtime library mismatch between the portable libraries and the CEF targets. |
| 51018736714 / 51018736846 / 51018736731 | Tests / Build / Chromium | failure | The frame used the architecture specific `SetWindowLongPtrW`, and the host compared a wide string with a narrow one. |
| 51019660941 / 51019661019 / 51019661076 | Tests / Build / Chromium | failure | The Chromium API check hard coded the header that declares each symbol, but Chromium moves declarations between headers. |
| 51021013883 / 51021013974 / 51021013895 | Tests / Build / Chromium | failure | The Chromium sandbox type was renamed. |
| 51022349387 / 51022349359 / 51022349511 | Tests / Build / Chromium | failure | The sandbox type name was still not accepted. |
| 51023765549 / 51023765502 / 51023765537 | Tests / Build / Chromium | failure | The sandbox type name was still not accepted. |
| **51024601780 / 51024601777 / 51024601858** | Tests / Build / Chromium | **all success** | — |

Each failure was diagnosed from the error annotations of the check run, fixed
and pushed. The full list of fixes is in `CHANGELOG.md`.

### The green run

Runs `51024601780` (Windows Build), `51024601777` (Windows Tests) and
`51024601858` (Chromium Build) are the final ones. Every job passed:

```
Chromium Build
  Acquire Chromium (windows64)   success
  Acquire Chromium (windows32)   success

Windows Build
  Build x64                      success
  Build x86                      success

Windows Tests
  Unit tests (no Chromium required)   success
  Chromium integration checks         success
    Download and verify Chromium         success
    Build the browser                    success
    Check the Chromium API surface       success
    Smoke test the browser host          success
```

The artifacts that were produced:

| Artifact | Size | Contents |
|---|---:|---|
| `IEReborn-x64` | 192,604,407 bytes | the 64 bit browser and the Chromium runtime |
| `IEReborn-x86` | 170,390,188 bytes | the 32 bit browser and the Chromium runtime |
| `IEReborn-chromium-windows64` | 995,330 bytes | the verified Chromium headers |
| `IEReborn-chromium-windows32` | 995,314 bytes | the verified Chromium headers |

The unit test job is the one that runs the 58 test cases; it does not need
Chromium, so it finishes in well under a minute and gives a fast signal. The
integration job downloads and verifies Chromium, builds the browser, checks
that the Chromium SDK still provides every API the project calls and starts
the browser host to prove that it comes up and shuts down again.
