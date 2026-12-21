# Build on GitHub Actions (no admin rights needed)

This is the easiest path on a school laptop because the Windows compiler runs on
GitHub's machines, not yours.

## What you need

- A free GitHub account
- This `IE-Reborn` folder (source only; do **not** upload the huge `Development/cef/full64` or `full86` folders)

## Steps

1. On GitHub, create a new **private** repository (for example `IE-Reborn`).
2. Upload the project files:
   - easiest: on the repo page click **Add file → Upload files**
   - drag the contents of `C:\Users\stum2017014310\IE-Reborn` (including `.github`)
   - make sure `.github/workflows/build.yml` is included
   - do **not** upload `Development/cef/full64`, `Development/cef/full86`, or `Development/build` (they are huge and ignored by `.gitignore`)
3. Open the **Actions** tab.
4. Click **Build IE Reborn** → **Run workflow**.
5. Wait for the Windows build to finish (both x64 and x86).
6. Open the finished run and download the artifacts:
   - `IEReborn-x64`
   - `IEReborn-x86`

Each artifact contains the staged DLL/EXE plus CEF runtime files.

## After downloading

Copy the artifacts back into:

```text
IE-Reborn\Development\build\stage\x64\
IE-Reborn\Development\build\stage\x86\
```

Then on a machine where you are allowed to run PowerShell scripts for your own user:

```powershell
cd C:\path\to\IE-Reborn
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Create-Icons.ps1
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Enable-IEReborn.ps1
```

This only writes per-user `HKCU` registry keys and can be removed with:

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Disable-IEReborn.ps1
```

## Notes

- The workflow downloads the exact CEF version used by this project (`156.0.35+gee5e2fa+chromium-156.0.8078.149`).
- The build is **untested until it runs**. If Actions reports compiler errors, paste the log here and I’ll fix the source.
- No Windows system binaries are modified. The browser host uses CEF's sandboxed bootstrap (`no_sandbox` is not enabled).
