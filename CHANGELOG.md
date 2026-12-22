# Changelog

All notable changes to IE Reborn are recorded here.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and the project uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

#### The HTTPS-first navigation policy

`Development/Chromium/ierb_urlpolicy.{h,cpp}` is the first small, testable
browser component. It is deliberately free of Windows and Chromium headers so
that the code which ships is exactly the code the tests exercise.

* A bare host typed by the user defaults to `https://`.
* An eligible `http://` navigation is upgraded to `https://`.
* Loopback, link-local and private-range hosts keep `http://`, so local
  development servers, routers, printers and NAS devices are not broken.
* HSTS policies are honoured, including `include_sub_domains`, and are
  persisted in `hsts.txt`.
* The certificate policy enum has no "ignore" value, so no caller can
  silently bypass a certificate error.
* A page loaded over a plain HTTP connection is labelled **Not secure** in
  the status bar.

The policy is applied in three places: when the frame resolves what the user
typed, when the host handles navigation that arrives over IPC, and in
`CefRequestHandler::OnBeforeBrowse`, where the upgrade happens *before* the
request leaves the browser.

#### Local browser profiles

`Development/Profiles/ierb_profiles.{h,cpp}`. Every profile owns an isolated
cache, download and extension directory. Supports creation, listing,
switching, safe removal and identifier sanitisation.

#### Downloads manager

`Development/Downloads/ierb_downloads.{h,cpp}`. Download history, the per
item state machine (pending, in progress, paused, completed, cancelled,
interrupted, failed), progress calculation, byte formatting and the on disk
JSON lines format.

#### DevTools policy

`Development/DevTools/ierb_devtools.{h,cpp}`. The F12 and Ctrl+Shift+I
shortcuts and the list of panels the embedded engine provides. Lighthouse is
reported as **unavailable** because the Chromium Embedded Framework does not
bundle the Lighthouse frontend, instead of advertising a feature that cannot
work.

#### Automated test suite

`Tests/` contains a dependency free test runner and **115 test cases** that
cover the navigation policy (27), the profiles (10), the downloads manager
(12), the DevTools policy (9), the application layer (23 — the tab model
and the engine notifications), the session state (6), the themes (4), the
extensions (16 — the registry, the durable records and the installation of
a package) and the archive reader (7). They compile and run on Linux and on
Windows, so the same sources are verified in both places.

The runner reports passed, failed and skipped counts separately and exits
non-zero when anything failed.

#### The proof of concept

`Development/Documentation/PROOF_OF_CONCEPT.md` describes the proof of
concept that drives the *shipping* binary from the outside. It verifies
that a classic IE11-style window exists, that the address bar reaches a
real HTTPS website, that the page is a Blink document with a working V8
runtime (modern CSS, ES2015 and WebAssembly are probed inside the
document), that the navigation buttons work and that the tab system works.

The browser publishes its state to a JSON file, so the test can verify what
the browser really did instead of what it claims. The state carries a
`closed` flag: the browser publishes the state one last time when it shuts
down, so that a reader can tell a browser that stopped from a browser that
never started.

Two automation channels drive the browser, and both run exactly the code
the tool bar buttons run:

* the command file (`--command-file=<path>`), which is polled by the frame,
* the window message (`WM_COPYDATA`), which carries the command between
  processes.

#### Durable extension installation

The installed extensions are persisted, including the enabled state of every
extension. The records live in `extensions.txt` and hold one extension per
line: `enabled|kind|path`. A file that an older version wrote only holds
the paths; such an extension is read as an enabled, unpacked extension.

The add-on manager lists the installed extensions with their state and can
add, remove, enable and disable them.

#### Installing an extension package

The add-on manager installs a CRX package directly: *Add package...* opens
the package, and the browser unpacks it itself.

`Development/App/ierb_zip.{h,cpp}` is a small ZIP reader with its own
DEFLATE decoder, so the browser does not need an external archiver. It
reads the central directory, understands the stored and the deflate method
and refuses everything else.

`Development/App/ierb_extensions.*` unpacks the package into a directory
that is named after the extension, so that an update replaces the previous
version. A package without a `manifest.json`, with an unknown manifest
version or with an entry that tries to escape the directory is refused, and
a refused package leaves nothing behind. The reader was checked against
the reference DEFLATE implementation over stored blocks, fixed and dynamic
Huffman blocks and long back references.

#### CI

Three workflows replace the previous single one:

* `windows-build.yml` — builds x64 and x86 and uploads the staged artifacts.
* `windows-tests.yml` — the unit tests (no Chromium needed, so the feedback
  loop stays short) plus the Chromium integration checks.
* `chromium-build.yml` — resolves and verifies the pinned Chromium revision.

The Chromium archive name and its SHA-1 are resolved from the official CEF
index and verified before the archive is unpacked. Nothing unverified is ever
installed into the build tree.

#### Build tooling

* `Build/Get-CefDistribution.ps1` — downloads, verifies and unpacks the
  pinned Chromium distribution.
* `Build/Validate-SourceTree.ps1` — verifies the original archive checksum,
  the project layout, the Chromium pin and that every source file is
  registered in the build.
* `Build/Check-CefApi.ps1` — verifies that the Chromium SDK declares every
  API the project uses.
* `Build/Smoke-Test.ps1` — starts the browser host, checks that it stays
  alive and shuts it down.
* `Build/Build-Step.ps1` — runs a build and publishes the compiler errors as
  check annotations when it fails.

#### The original files

* `Original/ie11.zip` is stored unchanged, with its SHA-256 recorded in
  `Original/SHA256SUMS.txt` and verified on every CI run.
* `Original/ie11/` holds the extracted reference copy and is not tracked by
  git.
* `Development/scripts/inspect-pe.py` is a read-only PE parser, built on the
  Python standard library, that reports the machine type, subsystem, image
  base, section table, import table, export table and version resource of
  every original binary.

### Changed

* **The repository layout now follows the structure from the project brief.**
  `Original/`, `Development/{AddIn,Browser,Chromium,Common,DevTools,
  Downloads,Extensions,Interface,Profiles,scripts}/`, `Build/`, `Tests/`,
  `Documentation/` and the three workflows.
* The root `CMakeLists.txt` is now the project entry point. The portable
  libraries and the test runner build without Chromium, so `cmake -S . -B
  build -DIERB_BUILD_BROWSER=OFF` works on any platform.
* `CMAKE_MSVC_RUNTIME_LIBRARY` is set to the static CRT for every target,
  because the Chromium Embedded Framework is built against it.
* The window procedure subclassing in the frame uses the architecture
  independent `SetWindowLongPtr` macro form.
* The Chromium download resolves the archive name and checksum from the
  official index instead of guessing the file name.

### Fixed

* The proof of concept sent its window message with a 16 byte
  `COPYDATASTRUCT`, while the native structure is 24 bytes long on a 64 bit
  build: the command id is a pointer sized value. The system read the
  fields at the wrong offsets, so the message carried the byte count in the
  command id and never carried a command at all.
* The browser only closed the active browser when it shut down, so the
  other tabs left their renderer behind. Every browser is closed now.
* The source tree validator compared repository relative paths against
  `CMakeLists.txt` entries, which are relative to `Development/`.
* The Chromium distribution check required a `libcef_dll_wrapper` directory
  that CEF 156 does not ship; the wrapper now lives in `libcef_dll`.
* The Chromium workflow looked for a `resources` directory; the distribution
  spells it `Resources`.
* The IE add-in did not link the navigation policy library, which produced
  unresolved externals for the HSTS store.
* The browser host compared the wide policy result with the narrow Chromium
  URL.
* `swprintf` uses `%ls` for wide strings: in the wide `printf` family `%s`
  means a *narrow* string, so the byte formatter produced `1.0 K` instead of
  `1.0 KB`.
* The `EXPECT_EQ` test macro bound a reference to a member of a temporary,
  which left a dangling reference.

### Documentation

* `Documentation/ARCHITECTURE.md` — what the original archive really
  contains, why replacing Trident inside `iexplore.exe` is impossible, and
  which components are kept and which are replaced.
* `Documentation/ORIGINAL_FILES.md` — the file inventory, the PE analysis and
  the modification and redistribution policy.
* `Documentation/HTTPS_POLICY.md` — the navigation rules and where they are
  applied.
* `Documentation/REPOSITORY.md` — the state of the repository, what was
  missing and the CI history.
* `Documentation/TEST_PLAN.md` — what runs automatically, what still needs a
  human and the pass, fail and skip reporting.
* `Documentation/FEATURE_STATUS.md` — an honest per feature status.
* `Documentation/BUILD.md` — how to build on Windows and in CI.

### Known issues

* Lighthouse is not available; the Chromium Embedded Framework does not
  bundle it.
* The IE frame overlay is experimental: Trident still runs underneath the
  Chromium content.
* Browser level themes can only change the browser's own controls. The
  Microsoft frame cannot be re-skinned by an add-in.
* The original archive contains Microsoft binaries without redistribution
  rights and the repository is public. See `Original/README.md`.

## [Earlier work]

The history before this changelog was introduced is described in
`Documentation/REPOSITORY.md`.
