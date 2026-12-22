# Recovery / rollback

All IE Reborn registration is **per-user** (`HKCU`). No machine policy, Edge install,
Windows security setting, or protected binary is changed.

## Immediate disable

```powershell
cd C:\Users\stum2017014310\IE-Reborn
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Disable-IEReborn.ps1
```

Then close and reopen **all** `iexplore.exe` processes. Check with Task Manager if needed.

The disable script removes only the exact GUID keys created by `Enable-IEReborn.ps1`.
Profile data is kept by default. To also delete local profile/cache/downloads metadata:

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Disable-IEReborn.ps1 -RemoveData
```

This deletes `%LOCALAPPDATA%\IE-Reborn`. It does not delete files you downloaded to
another folder.

## Registry backups

`Enable-IEReborn.ps1` exports every touched key to:

```
Development\backups\<timestamp>\*.reg
```

To restore one manually:

```powershell
reg import "C:\Users\stum2017014310\IE-Reborn\Development\backups\<timestamp>\<file>.reg"
```

If IE will not start, boot into Windows Safe Mode (third-party BHOs are not loaded),
run the disable script, then reboot normally.

## Diagnostics

- `%LOCALAPPDATA%\IE-Reborn\cef.log` — CEF startup/errors.
- `%LOCALAPPDATA%\IE-Reborn\downloads.jsonl` — download history records.
- Windows Event Viewer → Application — crashes from `iexplore.exe` or
  `IERebornBrowser.exe`.

Do not "fix" a failure by setting `--no-sandbox` or deleting Edge. Those changes weaken
security and are outside this project's safety boundary.
