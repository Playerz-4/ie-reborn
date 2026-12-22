# Building on GitHub Actions

The repository builds on GitHub's Windows runners, so a local Windows
machine with Visual Studio is not required.

## The workflows

| Workflow | What it does | Artifact |
|---|---|---|
| **Windows Build** | Builds the browser for x64 and x86. | `IEReborn-x64`, `IEReborn-x86` |
| **Windows Tests** | Runs the unit tests and the Chromium integration checks. | `IEReborn-test-report` |
| **Chromium Build** | Resolves and verifies the pinned Chromium revision. | `IEReborn-chromium-windows64`, `IEReborn-chromium-windows32` |

All three run automatically on every push to `main` and on every pull
request. They can also be started by hand from the **Actions** tab with
*Run workflow*.

## Getting the build

1. Open the **Actions** tab.
2. Pick **Windows Build** → **Run workflow**.
3. Wait for the run to finish (both architectures).
4. Download the `IEReborn-x64` and `IEReborn-x86` artifacts.

Each artifact contains the staged DLLs and executables plus the Chromium
runtime files.

## Installing the downloaded build

Copy the artifacts into:

```text
Development\build\stage\x64\
Development\build\stage\x86\
```

Then, on the machine that will run the browser:

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Create-Icons.ps1
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Enable-IEReborn.ps1
```

This only writes per-user `HKCU` registry keys and can be removed with:

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Disable-IEReborn.ps1
```

Read `Documentation/RECOVERY.md` before you enable it.

## The automatic route

`Development/scripts/Setup-IEReborn.ps1` downloads the latest successful
**Windows Build** artifact with the GitHub CLI, stages it and launches the
browser:

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Setup-IEReborn.ps1
```

`Launch-IEReborn.vbs` does the same from a double click.

## Notes

* The Chromium dependency is downloaded from the official CEF build server,
  pinned by version and verified against the SHA-1 published in the CEF
  index. A mismatch fails the run; nothing unverified is unpacked.
* No Windows system binary is modified. The browser host uses the CEF
  sandboxed bootstrap and the sandbox is never disabled.
* The binaries are not code signed, so Windows SmartScreen will warn on a
  real machine. Signing is required for distribution.
