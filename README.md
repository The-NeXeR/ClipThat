# ClipThat

A fast, minimal clipboard manager for Windows written in C.

ClipThat sits quietly in your system tray, saves what you copy to a local SQLite database, and opens a clean GPU-rendered popup when you press your hotkey. It defaults to your integrated GPU and sleeps at 0 FPS when idle so it stays out of the way.

## Features

- Persistent clipboard history backed by SQLite (saved as you copy, with duplicate detection and MRU ordering)
- Instant search and filter tabs (`All`, `Pinned`, `Text`, `Images`, `Files`)
- Pin important snippets so they stay at the top and survive history wipes
- Single-click or keyboard paste (`Enter`, `Shift + Enter`, `Alt + 1..9`)
- Hover actions for quick pinning and animated deletion
- Pause/resume capture and clear unpinned history from the system tray
- Configurable hotkeys, limits, startup behavior, and auto-update via `settings.ini`
- Embedded Rubik font bundled inside the executable (no extra runtime files)
- Silent startup auto-updater powered by GitHub Releases with a tray notification after updating

## Tech Stack

- **Language:** C11
- **Platform:** Win32 API (clipboard listener, global hotkeys, system tray, startup registry, WinHTTP)
- **UI Layout:** Clay v0.14
- **Rendering:** Raylib 5.5 (OpenGL 3.3, Per-Monitor DPI aware)
- **Storage:** SQLite3 (bundled amalgamation)
- **Build:** CMake

## Usage & Shortcuts

Press `Ctrl + Alt + H` to toggle the clipboard history popup (or right-click the ClipThat tray icon to open history, pause/resume capture, clear unpinned entries, or exit).

Inside the popup:

| Action | Shortcut / Input |
| --- | --- |
| Paste selected entry | Click or `Enter` |
| Paste as plain text | `Shift + Enter` |
| Pin / unpin entry | `Ctrl + P` or right-click |
| Delete entry | `Del` |
| Quick paste slot 1–9 | `Alt + 1` .. `Alt + 9` |
| Focus search | `/` or click search bar |
| Clear search / close | `Esc` |

*Paste, plain paste, pin, delete, and the global toggle hotkey can all be changed in `settings.ini`.*

## Data & Settings

ClipThat stores its files automatically under:

```text
%LOCALAPPDATA%\ClipThat\
```

- `clipThat.db` — clipboard history database
- `settings.ini` — history limits (`ramHistoryCount`, `dbHistoryCount`, `searchResultLimit`, `maxEntryChars`), `startWithWindows`, `autoUpdate`, global hotkey, and popup shortcuts

Restart ClipThat after editing `settings.ini` for changes to take effect.

## Building

### Requirements

- Windows
- CMake 3.15 or newer
- Git (CMake fetches Raylib 5.5 and Clay v0.14 automatically)
- A C compiler with the Windows SDK (for example, Visual Studio with the **Desktop development with C++** workload)

### Build Steps

From the `ClipThat` folder:

```sh
cmake -S . -B build
cmake --build build --config Release
```

The executable is written to `build\Release\ClipThat.exe`.

You can also open the `ClipThat` folder directly in Visual Studio (**File > Open > Folder**) and it will pick up `CMakeLists.txt` automatically.

## License

This project is licensed under the MIT License.

SQLite is released into the public domain. The bundled Rubik font is licensed under the SIL Open Font License (`ClipThat/resources/fonts/OFL.txt`).
