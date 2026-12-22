# IE Reborn — proof of concept

This document describes the proof of concept that is implemented in this
repository: a real, self-contained Windows application that shows a classic
Internet Explorer 11 interface and renders modern websites with Blink and V8.

The architecture it is based on is described in [`ARCHITECTURE.md`](ARCHITECTURE.md).

---

## 1. What the proof of concept demonstrates

| # | Requirement | How it is demonstrated | Where |
| --- | --- | --- | --- |
| 1 | A classic IE-inspired Windows application window | A native Win32 window (`IERebornFrameClass`) with the IE11 chrome: menu bar, tab strip, tool bar, favourites bar, status bar | `Development/Browser/ierb_frame.cpp` |
| 2 | Address bar | A real edit control; the URL is normalised by the HTTPS-first policy and handed to the engine | `Development/Browser/ierb_frame.cpp`, `Development/Chromium/ierb_urlpolicy.*` |
| 3 | Navigation buttons | Back, Forward, Stop, Refresh and Home, drawn with the Segoe UI Symbol glyphs, with correct enabled/disabled states | `Development/Browser/ierb_frame.cpp` |
| 4 | Blink-powered browser content area | The renderer is a Chromium child window created with `CefWindowInfo::SetAsChild`; a probe that *runs inside the page* proves that the document is Blink and that V8 works | `Development/Browser/ierb_cefengine.cpp`, `Development/App/ierb_app.cpp` |
| 5 | A working modern website | The proof of concept test loads a real HTTPS website and asserts on the title, the DOM size and the engine features | `Build/Poc-Test.ps1` |
| 6 | A functional tab system | Tabs are created, selected and closed by the application layer; each tab owns its own renderer and its own history | `Development/App/ierb_app.*` |

---

## 2. How it is put together

```
Development/App/          the application layer (portable, no Chromium, no Windows)
  ierb_app.*              tab model, navigation, favourites, themes, extensions
  ierb_engine.h           the seam: IContentEngine
  ierb_session.*          the observable session state
  ierb_theme.*            importable themes
  ierb_extensions.*       the extension registry and CRX validation
  ierb_text.*             small text helpers

Development/Browser/      the interface and the engine adapter
  ierb_frame.*            the native IE11-style interface (Windows)
  ierb_cefengine.*        IContentEngine implemented on top of CEF (Windows)
  ierb_host.*             the CEF client, the process plumbing, the probe

Development/Chromium/     the pinned Chromium version and the navigation policy
```

The application layer never sees a Chromium type. The interface layer never
sees a Chromium type. The only file that knows about both is
`ierb_cefengine.cpp`, which implements the seam.

### 2.1 The Blink/V8 probe

When the engine reports that a document has finished loading, it injects a
small script into that document. The script reads

* `navigator.userAgent`,
* `document.readyState`,
* `CSS.supports('display','grid')` — modern CSS,
* `Promise`, `Symbol`, `Map` — ES2015,
* `typeof WebAssembly`,
* `document.getElementsByTagName('*').length`,
* `location.protocol`,

and reports the result back through the document title. The browser process
receives the new title, parses the payload, restores the page's own title and
publishes the result in the session state.

Because the probe runs *inside* the rendered document, it can only succeed if
the content area really is a Blink document with a working V8 runtime. A
document that identifies itself as Trident is explicitly reported as a
failure — the project must never fall back to the legacy engine.

### 2.2 The observable session state

The application layer writes its state to a JSON file:

```
--session-file=<path>
```

The file is written atomically (write to a temporary file, then rename), so a
reader never sees a half-written state. See `Development/App/ierb_session.*`.

The state carries the URL, the title, the load state, the history buttons, the
tabs, the engine and the result of the Blink/V8 probe. It also carries a
`closed` flag: the browser publishes the state one last time when it shuts
down, so that a reader can tell a browser that stopped from a browser that
never started.

### 2.3 The automation channel

In proof of concept mode (`--poc`) the frame runs the commands of a test.
There are two channels, and both run exactly the same code — the code the
tool bar buttons run — so a test that drives the commands verifies the
buttons as well.

**The command file** is the channel of record:

```
--command-file=<path>
```

The frame polls the file. The file holds three lines: a sequence number, the
command and its argument.

| Command | Argument | Effect |
| --- | --- | --- |
| `navigate` | a URL | navigates the active tab, exactly like the address bar |
| `newtab` | a URL | opens a new tab and selects it |
| `back`, `forward`, `stop`, `reload` | — | runs the same code the tool bar buttons run |
| `select` | the index of a tab | selects a tab |
| `devtools` | — | opens the developer tools for the active tab |

The sequence number makes sure that a command runs exactly once, even when
the file is read while it is being written. The file channel needs no
operating system support at all, so it works between processes, between
sessions and on a build agent without an interactive desktop.

**The window message** is the second channel. The frame accepts
`WM_COPYDATA` messages:

| Message | Payload | Effect |
| --- | --- | --- |
| `IERB_NAVIGATE` | a URL | navigates the active tab, exactly like the address bar |
| `IERB_NEWTAB` | a URL | opens a new tab and selects it |
| `IERB_COMMAND` | `back`, `forward`, `stop`, `reload`, `select:<index>`, `devtools` | runs the same code the tool bar buttons run |

The message carries the native structure of the system:

```c
typedef struct tagCOPYDATASTRUCT {
  ULONG_PTR dwData;   // the command id
  DWORD     cbData;   // the number of payload bytes
  PVOID     lpData;   // the payload
} COPYDATASTRUCT;
```

The command id is a *pointer sized* value, so the structure is 24 bytes long
on a 64 bit build and 12 bytes long on a 32 bit one. A sender that uses the
wrong field widths does not send a broken message, it sends a message the
system reads at the wrong offsets: the command id then contains the byte
count and the byte count contains the first half of the payload pointer.

The payload is UTF-8 text with a terminating zero, and the byte count is the
number of bytes that are copied into the browser.

A `WM_COPYDATA` message that carries data between processes needs the handle
of the sending window, so that the system knows which process the data
belongs to. The proof of concept test therefore creates a window of its own
and sends the messages from it.

Both channels are **off by default**. They are opened by `--automation`, by
the proof of concept mode (`--poc`) and by the command file, because naming
the command file is already an explicit request to be driven. They exist so
that the proof of concept test can drive the *shipping* binary from the
outside and verify the real code paths rather than a test double.

---

## 3. Running it

### 3.1 Build

```powershell
./Build/Build.ps1 -Architecture x64
```

The build downloads the pinned CEF distribution
(`156.0.35+gee5e2fa+chromium-156.0.8078.149`), verifies its checksum,
configures CMake and builds `IERebornBrowser.exe` plus the BHO.

### 3.2 Run it by hand

```powershell
Development\build\stage\x64\IERebornBrowser.exe --url=https://example.com/
```

or with an imported theme and an observable session file:

```powershell
Development\build\stage\x64\IERebornBrowser.exe `
    --url=https://example.com/ `
    --session-file=session.json `
    --poc
```

### 3.3 Run the automated proof of concept

```powershell
./Build/Poc-Test.ps1 -BuildDir 'Development/build/stage/x64'
```

The script

1. starts the browser with `--poc`, a session file, a command file and a
   trace file,
2. finds the IE11-style frame window (`FindWindow("IERebornFrameClass")`, or
   the window handle the browser publishes in the session file),
3. waits for the first page to load and asserts on the session state
   (URL, title, TLS, engine, Blink/V8 probe, tab count),
4. navigates to a second site through the command file and checks that the
   *Back* button becomes available,
5. drives *Back* and *Forward* and checks the history state,
6. opens a second tab, selects it and selects the first one again through the
   window message channel,
7. shuts the browser down.

Every check is reported individually as a workflow annotation, so the result
of the proof of concept is visible in the pull request without opening the
log of the job. The engine trace is part of that report as well.

Every check is reported individually; the script fails with a non-zero exit
code when any check fails. On a runner without an interactive desktop the
script reports **SKIPPED** rather than pretending it passed.

### 3.4 Command line reference

| Switch | Effect |
| --- | --- |
| `--url=<url>` | the URL to open at start-up |
| `--session-file=<path>` | publish the observable session state to this file |
| `--theme=<path>` | import a theme (JSON) at start-up |
| `--trace-file=<path>` | write a trace of every engine event to this file |
| `--command-file=<path>` | read the automation commands from this file |
| `--poc` | enable the Blink/V8 probe and the automation channels |
| `--poc-timeout=<seconds>` | close the browser automatically after N seconds |

---

## 4. The command line switches are read from the raw command line

CEF's bootstrap hands the original command line to the browser process, so the
switches are read directly from it. `--url=`, `--session-file=`, `--theme=`,
`--trace-file=`, `--command-file=` and `--poc-timeout=` use the
`--name=value` form; `--poc` is a flag. A value that contains spaces may be
quoted.

---

## 5. What the proof of concept does *not* cover

These are real product features that the architecture supports but that the
proof of concept does not implement yet (see `ARCHITECTURE.md` §8 for the
effort estimate):

* the favourites manager (the favourites *bar* works and reads the Windows
  `.url` shortcuts, but there is no tree editor, no import/export dialog);
* the download manager UI (the state machine, the history and the
  resume/cancel callbacks work; the window does not exist yet);
* the extension manager UI (CRX packages are validated, unpacked and loaded;
  there is no store, no permission UI and no update path);
* the theme gallery (the format, the import and the export work; there is no
  gallery and no preview);
* the profile switcher UI (the isolation works; there is no dialog);
* accessibility (UIA, high contrast, RTL) and the installer.

The proof of concept deliberately does **not** fake any of these. Where a
feature is missing, the documentation says so.
