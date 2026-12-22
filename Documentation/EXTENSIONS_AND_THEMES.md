# Extensions and themes

## Install a CRX

```powershell
powershell -ExecutionPolicy Bypass -File .\Development\scripts\Install-Crx.ps1 -Path .\my-extension.crx
```

The script:

1. Verifies the `Cr24` header and CRX version 2/3.
2. Rejects malformed or oversized packages.
3. Reads `manifest.json` and requires Manifest V2 or V3 with `name` and `version`.
4. Rejects zip-slip paths.
5. Extracts to `%LOCALAPPDATA%\IE-Reborn\Extensions\<name>-<version>`.
6. Adds that directory to `%LOCALAPPDATA%\IE-Reborn\extensions.txt`.

Restart Internet Explorer completely. The CEF host reads `extensions.txt` at startup
and appends `--load-extension=<joined paths>` plus `--disable-extensions-except`.

## Unpacked extensions

A folder containing `manifest.json` can be added from the **Add-ons** toolbar button
or by adding its absolute path to `extensions.txt`. Removing it from the list does not
delete the folder. Use `-Force` with `Install-Crx.ps1` to replace an existing install.

## Known extension gaps

- No Chrome Web Store install/update.
- No Chrome-style toolbar action strip inside IE chrome.
- No full permissions UI. Chromium enforces permissions declared in the manifest.
- Manifest V3 behavior varies by CEF version; test each extension.

## Themes

Open the **Themes** toolbar button. Choices:

- `classic` — authentic IE11 appearance (default)
- `light`
- `dark`
- `custom` — opens a color picker and writes `accent=<RRGGBB>`

Values are stored in `%LOCALAPPDATA%\IE-Reborn\profile.txt`. Because IE owns the
browser frame, only IE Reborn dialogs/controls can react to these values. A full
Chrome-theme-to-IE-frame translation is not implemented.

## Profiles

The **Profile** button shows the local Windows account (`GetUserNameW`) and the CEF
profile directory. It does not read Microsoft tokens, passwords, or browser cookies,
and it does not trigger Microsoft sign-in.
