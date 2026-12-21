# Test plan (run only after a successful build)

Nothing below is considered verified until the commands are run and results are
recorded here or in `FEATURE_STATUS.md`.

## 1. Build

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Build.ps1
```

Expected: `Development/build/stage/x64/` and `x86/` each contain `IERebornBHO.dll`,
`IERebornBrowser.dll`, `IERebornBrowser.exe`, `libcef.dll`, `icudtl.dat`,
`resources.pak`, and `locales\`.

## 2. Preflight

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Test-IEReborn.ps1
```

Do not pass `-Launch` yet. Confirm all staged files and per-user registry keys.

## 3. Reversible enable

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Enable-IEReborn.ps1
```

Confirm a timestamped backup exists under `Development\backups\`. Close every
`iexplore.exe` process before testing.

## 4. Runtime checks

1. Launch IE with a harmless page such as `https://example.com`.
2. Confirm `IERebornBrowser.exe` is running.
3. Check `%LOCALAPPDATA%\IE-Reborn\cef.log` for sandbox/loader errors.
4. Press F12 in the content area; confirm Chromium DevTools opens.
5. Press Ctrl+Shift+I; confirm the same.
6. Open the Downloads/Add-ons/Profile/Themes toolbar buttons; confirm each dialog
   opens and persists settings.
7. Download a small test file; confirm the JSONL record and classic dialog row
   appear. Do not execute downloads.
8. Install a small unpacked MV3 extension with `Install-Crx.ps1` or the Add-ons
   dialog, restart IE, and record which APIs actually work.

## 5. Rollback

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Disable-IEReborn.ps1
```

Close all IE processes again. Confirm IE returns to normal rendering without
deleting Edge or changing machine policy.

## 6. Record results

Update `FEATURE_STATUS.md` with `Implemented` only for checks that passed. Mark
failures explicitly; do not weaken sandbox settings to make a test pass.
