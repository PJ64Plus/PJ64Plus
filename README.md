# PJ64+

PJ64+ is a free and open-source **Nintendo 64 and 64DD emulator for Windows**. It is an
independent fork of Project64 3.0.1 that keeps the proven emulation core and plugin
system, and replaces the classic ROM list with a shell built around cover art and fast
browsing.

It is made for a simple everyday situation: you have a folder full of Nintendo 64 ROMs
and you want to pick one and play. Instead of scrolling through filenames, PJ64+ shows
your collection as cover art, with instant search, region filters, favorites and a
recently played list, in one consistent dark interface.

> PJ64+ is an independent fork of Project64 and is not affiliated with or endorsed by
> the Project64 team.

## What it is

- **A new front end on a proven core.** Emulation, plugins, save states, cheats and
  enhancements come from Project64 3.0.1; PJ64+ replaces the browser around them.
- **A library for real collections.** Grid and table views, two grid densities, search
  across every ROM field, `ALL / USA / EU / JAPAN` filters, favorites and recents.
- **Cover art first.** Separate title art and box art sets, forgiving filename matching,
  a placeholder when art is missing, and a cache that keeps large libraries responsive.
- **One dark interface.** Menu bar, popups, status bar, settings pages and plugin
  configuration dialogs all use the same palette.
- **A drop-in for existing setups.** The plugin system and the Project64 configuration,
  save and data formats are unchanged. File names keep the Project64 prefix on purpose,
  so nothing needs to be migrated.
- **A 32-bit Windows build** that runs on 64-bit Windows 10 and 11.

## What it is not

- Not a new emulator core. Compatibility comes from Project64 3.0.1 and its plugins.
- Not a ROM or cover downloader. You provide your own dumps and cover art; the builds do
  not bundle any cover images.
- Not a ROM manager. PJ64+ reads your ROM directory and caches the list; it never
  renames, moves or edits your files.
- Not affiliated with, or endorsed by, the Project64 team.

## Features

### Library

- **Grid and table views**, switchable at any time and sharing one filtered, sorted list
  and the same selection.
- **Grid densities**: `Compact` and `Large`, both remembered between sessions.
- **Table columns**: `Game`, `Version`, `Region`, `Genre`, `Players`, `Status`, `ID`,
  `Filename` and `Fav`. Click a header to sort, click again to reverse; the active column
  and direction are marked with a teal arrow.
- **Search** across title, filename, path, internal name, CartID, status, genre,
  developer, version and region. Press `/` to focus the field; `Esc` clears and closes it.
- **Region filter** `ALL | USA | EU | JAPAN`, from the file name with the ROM header as
  fallback, combined with the active search.
- **Library, Recent and Favorites** sections. A star in the table and on each grid tile
  adds or removes a game without starting it; the choice is saved immediately.
- **Compatibility icons** for compatible, issues, unsupported and unknown statuses, with
  the full text as a tooltip after one second.
- **Hover tooltips** explain every top-bar control.

### Emulation

- Project64 3.0.1 core with **Nintendo 64 and 64DD** support, RSP emulation, save states,
  cheats, enhancements and the complete Project64 plugin system.
- **GLideN64** ships as the default graphics plugin. Project64 Video, Jabo's Direct3D8,
  Project64-Audio, Jabo's DirectSound, Project64-Input, NRage and RSP 1.7 are included as
  alternatives.
- The **debugger** is included but disabled by default; it can be turned on in the
  advanced settings.
- A **32-bit, large-address-aware** executable, so expansion-heavy ROM hacks have the
  memory they need.

### Shell

- **Dark theme** throughout: background `#0B0F13`, surfaces `#151D23`, borders
  `#2D3438`, accent `#35BDA9`, hover `#202B34`.
- **Play typeface** bundled with the application, single-colour teal menu icons and
  right-aligned menu shortcuts.
- **Sensible window behaviour**: the menu bar stays available above a windowed game,
  hides in fullscreen, and the shell returns at its normal size when the game closes.
- **Keyboard and gamepad navigation** for the whole library.
- **About and API docs** in the same style as the rest of the shell.

## Getting started

### Download

Builds are published on the project's GitHub page: <https://github.com/PJ64Plus/PJ64Plus>

- **Installer** — `Setup PJ64Plus.exe` installs to `C:\Program Files (x86)\PJ64Plus`
  with the emulator, plugins, language files, cheats, enhancements and licenses. It does
  not include covers; the first start creates a clean configuration.
- **Portable ZIP** — `PJ64Plus-Win32.zip` contains the same files and does not include
  cover art either. Unpack it anywhere and run `PJ64Plus.exe`. Settings, saves and logs
  stay inside that folder.

Cover art is not distributed with the releases. Put your own PNG sets in
`Config\Covers\title_covers` and `Config\Covers\box_covers`; see [Covers](#covers).

PJ64+ uses its own installer identity and folder, so it can be installed next to an
existing Project64 installation without touching it.

### First run

1. Start `PJ64Plus.exe`.
2. Choose **File > Choose ROM Directory...** and select the folder that holds your ROMs.
3. Use **File > Refresh ROM List** after adding or removing files. Automatic refresh can
   be enabled in the settings.
4. Select a game and press `Enter`, double-click it, or press **A**/**Start** on a
   gamepad.
5. Return to the library with **File > End Emulation** or `F12`.

Language, plugins and controller mappings are available from the File and Options menus.
On first start PJ64+ creates `Config\Project64.cfg`.

## Controls

| Input | Action |
|-------|--------|
| Arrow keys, Home/End, PageUp/PageDown | Move through the library |
| `Enter` | Start the selected game |
| Mouse click / double-click / wheel | Select / start / scroll |
| `/` | Focus the search field |
| `Esc` | Clear and close the search field |
| `Tab` | Switch between grid and table |
| Gamepad D-pad | Move through the library |
| Gamepad **A** or **Start** | Start the selected game |
| Gamepad **Y** | Switch between grid and table |
| Gamepad **B** | Focus the search field |
| Gamepad **Back** | Clear the filter |

## Covers

Cover art is not included in the source tree or the releases. Create these sets
yourself and place them under `Config\Covers\`:

```text
Config\Covers\title_covers\   title logos / title art (TITLE)
Config\Covers\box_covers\     boxes / box art (BOX)
```

Choose **TITLE** or **BOX** in the toolbar; the choice is remembered. For each set the
shell tries `<CartID>.png`, then the ROM filename, the RDB good name, the database name,
the internal ROM name and finally the filename with extension. Matching is
case-insensitive and forgiving: text in `()`, `[]` or `{}` is ignored, punctuation
collapses, a leading `The` or release number is optional and word order does not matter.
The first match wins. A missing cover shows a placeholder letter; the other set is never
used as a fallback.

Decoded previews are cached in `Config\Covers.title.cache` and
`Config\Covers.box.cache`. The cache is keyed by ROM filename and rebuilt automatically
when the set changes; **Options > Rebuild Cover Cache** forces a full rebuild. See
`Config\Covers\README.txt` for the full rules.

## System requirements

- **Operating system**: Windows 10 or 11 (the release is a 32-bit build)
- **CPU**: Intel or AMD processor with SSE2 support
- **RAM**: 512 MB or more
- **Graphics card**:
  - DirectX 8 capable (Jabo's Direct3D8)
  - OpenGL 1.1 capable (Project64 Video)
  - OpenGL 3.3 capable (GLideN64)

## Building from source

PJ64+ ships as a 32-bit Windows release built with `build_all.bat`, which produces the
executable, all plugins, the installer and the portable ZIP in one run. Cover art is not
part of the build.
Requirements, the build stages, outputs and troubleshooting are documented in
[BUILD.md](BUILD.md).

## Configuration and data

- `Config\Project64.cfg` — settings, created on first start
- `Config\Covers\` — cover art and its caches
- `Config\Cheats\`, `Config\Enhancements\` — cheat and enhancement files
- `Save\`, `Screenshots\`, `Logs\`, `Textures\` — user data
- `Lang\*.pj.Lang` — language files

The Project64 names for configuration and data files are kept on purpose, so existing
formats, keys and plugin names continue to work.

## Documentation

- `BUILD.md` — build requirements, stages and release artefacts
- `CHANGELOG.md` — everything that changed in this fork, newest first
- `apidoc.htm` — JavaScript scripting API, also installed next to the executable
- `Config\Covers\README.txt` — cover files and lookup rules
- `Source\GLideN64\VENDORED.md` — what this fork changed in the vendored GLideN64
- `license.md` — the GNU GPL v2

## License

PJ64+ and the Project64 core are licensed under the GNU GPL v2; see `license.md`.

- **GLideN64** — GPLv2, vendored and modified by this project; see
  `Source\GLideN64\VENDORED.md`.
- **SDL** — zlib license.
- **Play typeface** — SIL Open Font License 1.1; see
  `Source\Project64\UserInterface\Fonts\OFL.txt`.
- **Lucide icons** — ISC license; `search` and `x` are additionally derived from Feather
  (MIT); see `Source\Project64\UserInterface\Icons\LICENSE-Lucide.txt`.

If you redistribute a build, make the corresponding source code available; the GPLv2
requires that when distributing.

## Credits

None of this would exist without Project64. Our thanks go to the original Project64
developers and to everyone who has contributed to the core, plugins, documentation and
compatibility database over the years.

Honorable mentions: Jabo, Smiff, Gent, Jahra!n, Witten, RadeonUser, Azimer, Shygoo, Frank,
LuigiBlood, theboy181, Gonetz, BlueToonYoshi, Kimbjo, Melchior, retroben, AIO and krom.
