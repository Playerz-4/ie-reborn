# The original Internet Explorer 11 files

This directory holds the reference material for the original browser. Nothing
in here is ever modified by a build.

| Path | Tracked by git? | What it is |
|---|---|---|
| `ie11.zip` | yes | The archive exactly as it was downloaded. |
| `SHA256SUMS.txt` | yes | The expected SHA-256 of the archive. |
| `ie11/` | **no** (git-ignored) | The extracted archive, for inspection. |

## Integrity

`ie11.zip` is stored byte for byte as downloaded. Its SHA-256 is

```
8559f6f1f837dd63d978388a744e6161daf04ca740ffaea77883ee685028a2cd
```

and is recorded in `SHA256SUMS.txt`. `Build/Validate-SourceTree.ps1` recomputes
it on every CI run and fails the build when it does not match, so an
accidentally modified archive can not pass unnoticed.

## Extracting

```powershell
Expand-Archive -Path Original\ie11.zip -DestinationPath Original -Force
```

or on any platform:

```bash
unzip -q Original/ie11.zip -d Original/
```

The extracted directory is git-ignored. It is a copy, never the master.

## Inspecting

```bash
python3 Development/scripts/inspect-pe.py Original/ie11
python3 Development/scripts/inspect-pe.py Original/ie11 --json
```

`inspect-pe.py` is a read-only PE parser built on the Python standard
library. It reports the machine type, subsystem, image base, section table,
import table, export table and version resource of every executable and DLL.
It never writes to its input.

The findings are written up in `Documentation/ORIGINAL_FILES.md` and
`Documentation/ARCHITECTURE.md`.

## Modification policy

* `Original/` is read-only reference material and the recovery source.
* `iexplore.exe`, `ieframe.dll`, `mshtml.dll`, `IEShims.dll` and
  `hmmapi.dll` are Microsoft binaries. They are Authenticode signed and, in
  the case of `ieframe.dll` and `mshtml.dll`, Windows component store
  components. Modifying them breaks the signature, breaks Windows Component
  Based Servicing and breaks Windows Update. **IE Reborn never modifies,
  replaces or patches them.**
* The development sources live in `Development/`. The development shell uses
  the original icon resources as visual reference only.

## Redistribution notice

The archive contains Microsoft binaries. Microsoft has not granted
redistribution rights for Internet Explorer binaries, and this repository is
public, so the archive is publicly downloadable.

**The repository owner should decide how to handle this.** The options, from
simplest to most involved:

1. Make the repository private. Nothing else has to change.
2. Stop tracking the archive and keep it outside git. It is reproducible
   from the source URL:
   ```bash
   git rm --cached Original/ie11.zip
   echo "Original/ie11.zip" >> .gitignore
   ```
3. Obtain explicit permission from Microsoft before publishing the archive.

No history rewrite was performed, because rewriting published history is not
a reversible change and is the owner's decision.
