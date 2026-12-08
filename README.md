# PJ64+

PJ64+ is a free and open-source Nintendo 64 and 64DD emulator for Windows, built on the
Project64 core. It combines the proven Project64 emulation core and plugin system with a
redesigned shell: a cover-art library with grid and table views, quick search and region
filters, favorites, recently played games and a clean dark interface.

The goal is simple: make your N64 collection easy to browse and play, without compromising
the compatibility Project64 is known for.

> PJ64+ is an independent fork of Project64 and is not affiliated with or endorsed by the
> Project64 team.

## Highlights

- **Cover-art library** with a grid and a table view, switchable at any time.
- **Search** across title, filename, path, internal name, CartID, status, genre, developer,
  version and region.
- **Region filter** (`ALL | EU | USA | JAPAN`) that works together with search.
- **Favorites** and **Recent**, next to the full library.
- **Sortable table** with game, version, region, genre, players, status, ID, filename and
  favorite columns.
- **Dark interface** with a teal accent, including the menu bar, popups, status bar and the
  Windows title bar.
- **One browser**: the old `SysListView32` list, the classic view and all related toggles are
  gone.
- **Plugin-based emulation** inherited from Project64: video, audio and input plugins, save
  states, cheats and enhancements.

## Using the shell

### Views

- **Grid**: tiles with cover art, five per row by default.
- **Table**: columns `Game | Version | Region | Genre | Players | Status | ID | Filename | Fav`.
  The region cell shows the code and a small GDI flag; the version comes from `(V1.x)` or the
  ROM header (`M4`/`M5` stay revision markers).
- The status column only shows an icon: a check mark (compatible), an orange triangle (issues),
  a red circle with an X (not supported) or a grey circle with a question mark (unknown).
  Hovering for a second shows the full status text as a tooltip; in the grid the same applies
  to the status icon in the metadata.
- Switch views with the `Table` / `Grid` buttons in the top bar, with `Tab`, or with **Y** on a
  gamepad.
- Both views share the same filtered and sorted ROM list and the same selection.
- Click a column header to sort; click again to reverse the direction. The active column and
  direction are shown with a teal arrow.

### Favorites

- The `Favorites` tab sits next to `Library` and `Recent`.
- In the table the last column (`Fav`) holds a star in a square; in the grid the same button
  sits to the right of the game title.
- An empty grey star adds a ROM to the favorites; a filled teal star removes it again. The
  choice is saved immediately in `Config\Project64.cfg`.
- Clicking the star never selects or starts the ROM.
- Click the `Fav` header to sort by favorite; click again to reverse the order.
- The `Favorites` tab only shows marked ROMs and follows the active region filter and search
  text.

### Search

- Click the search field or press `/` to type.
- The filter matches title, filename, full path, internal name, CartID, status, genre,
  developer, version and region (code and name).
- Search always combines with the active region filter: only ROMs that match both are shown.
- `Backspace` deletes characters. Click the `X` in the field to clear it, or press `Esc` to
  clear the filter and close the field.
- While the search field is active, menu accelerators are ignored, so typing never triggers a
  shortcut.

### Region filter

- The segmented control `ALL | EU | USA | JAPAN` sits between `Grid` and the search field.
- The region comes from the filename (`(E)/(EU)`, `(U)/(USA)`, `(J)`), with the ROM header as
  fallback. Unknown regions are only listed under `ALL`.
- `ALL` resets the filter; clearing the search text keeps the selected region.

### Controls

- **Keyboard**: arrow keys, Home/End, PageUp/PageDown; Enter starts the selected ROM.
- **Mouse**: click to select, double-click to start, scroll wheel scrolls.
- **Gamepad (XInput)**: D-pad navigates, **A** or **Start** starts a ROM, **Y** switches views,
  **B** activates the search field and **Back** clears the filter.

### Theme

The shell, menu bar, popup menus, status bar and Windows title bar share one dark palette:

| Role                | Colour    |
|---------------------|-----------|
| Background          | `#0B0F13` |
| Surface             | `#151D23` |
| Border              | `#2D3438` |
| Accent              | `#35BDA9` |
| Menu and status bar | `#10161B` |
| Hover / selection   | `#202B34` |

Menu icons are single-colour teal. Menubar icons are 24 px, popup icons 20 px, and checked
items draw a tick in the icon slot.

### Window and fullscreen

- The shell starts at 1170x702 (logical, DPI-scalable), exactly enough for two rows of five
  grid tiles.
- While a game runs in a window, the PJ64+ menu bar stays visible and clickable; the window
  reserves space above the game picture so the menu bar never overlaps it.
- In fullscreen the menu bar is hidden.
- When a game loads, the GFX plugin resizes the window itself; the shell does not drive that
  resolution.
- After a game closes, the window returns to 1170x702, or stays maximized if it was maximized
  before the game. This also works via `End Emulation` and `F12`.
- The shell shows itself whenever no game is running, and returns automatically after a game
  closes.
- There is no F9/Escape toggle and no setting for the old browser anymore.
- The chosen view, region filter and section (`Library`/`Recent`/`Favorites`) are remembered in
  `Config\Project64.cfg`.

## Covers

Two sets of PNG covers ship under `Config\Covers\`, using No-Intro filenames:

```text
Config\Covers\title_covers\   title logos / title covers
Config\Covers\box_covers\     boxes / box art
```

For each set the shell tries these names in order:

1. `<CartID>.png` (for example `NSME.png`)
2. `<ROM filename without extension>.png` (for example `Super_Mario_64_(USA).png`)
3. the game's good name from the RDB, falling back to the ROM filename
4. the game's database name, if it is not a placeholder
5. the ROM's internal name
6. the ROM filename including its extension

The first match wins. Matching is case-insensitive and forgiving: text inside `()`, `[]` or
`{}` is ignored, punctuation and repeated spaces collapse, a leading `The` or a leading release
number is optional, and word order does not matter. So `Super Mario 64 (USA).png`,
`Super_Mario_64.png` and `Super Mario 64.png` all resolve to the same game.

Choose **TITLE** or **BOX** in the toolbar to pick the set used by the tiles; the choice is
saved in `Config\Project64.cfg`. If a cover is missing from the selected set, the tile shows a
placeholder letter instead of falling back to the other set, so title art and box art never get
mixed. Covers are scaled with aspect-ratio preservation and halftone filtering.

Decoded previews are cached in `Config\Covers.title.cache` and `Config\Covers.box.cache`; the
PNGs themselves are never modified. The cache is keyed by the ROM filename, not by CartID, so
ROMs that share a CartID keep separate cache entries. The cache is rebuilt automatically when
the PNG count or modification time changes. Use `rebuild-cover-cache.bat` to clear both caches
by hand (it only deletes the caches and their `.tmp` files).

`Config\Covers\convert-to-argb.ps1` converts new palette PNGs to 32-bit ARGB, keeping a backup in
`Config\Covers\_original`. See `Config\Covers\README.txt` for details.

## System requirements

- **Operating system**: Windows 10 or 11 (the release is a 32-bit build)
- **CPU**: Intel or AMD processor with SSE2 support
- **RAM**: 512 MB or more
- **Graphics card**:
  - DirectX 8 capable (Jabo's Direct3D8)
  - OpenGL 1.1 capable (Project64 Video)
  - OpenGL 3.3 capable (GLideN64)

## Download and installation

Builds are published on the project's GitHub page: https://github.com/

- **Installer** — `Setup PJ64Plus.exe` installs to `C:\Program Files (x86)\PJ64Plus` with the
  emulator, plugins, language files, cheats, enhancements and licenses. It does not include
  covers; the first start creates a clean configuration.
- **Portable ZIP** — `PJ64Plus-Win32.zip` contains the same files plus the PNG covers and the
  license files. Unpack it anywhere and run `PJ64Plus.exe`.
- **Cover pack** — `PJ64Plus-Covers.zip` contains only `Config\Covers`, for installer users or
  to update cover art separately. Unpack it above the folder that holds `PJ64Plus.exe`.

On first start PJ64+ creates `Config\Project64.cfg`. File and folder names keep the Project64
prefix on purpose, so data formats, config keys and plugin names stay compatible.

## Building from source

Requirements:

- Windows 10/11
- Visual Studio 2022 with the `Desktop development with C++` workload (v143 toolset) and the
  Windows 10/11 SDK
- Git (only to clone or update; a source zip without `.git` builds too)

```bat
git clone https://github.com/<owner>/<repo>.git PJ64Plus
cd PJ64Plus
build.bat win32
```

The build writes `bin\Release\PJ64Plus.exe`. `build.bat` checks that the vendored GLideN64 and
SDL sources are present; they are part of the repository, so no submodules or downloads are
needed.

Useful options:

```bat
build.bat win32                Release Win32 build
build.bat win32 -fast          build with all CPU cores
build.bat win32 -allplugins    also build the input and GLideN64 plugins
build.bat win32 -installer     also build the installer
build.bat win32 -package       also build the portable ZIP and cover pack
```

Run `clean.bat` for a from-scratch build. It removes the MSBuild intermediate files, package
staging and generated binaries while keeping your configuration, covers, saves, logs and the
runtime plugins. It refuses to run while PJ64+ or Project64 is open.

## Packaging

`build_all.bat` performs a complete release in one run: it builds Release Win32 with all
plugins, the installer, the portable ZIP and the cover pack, then checks that every artefact
exists. It calls `build.bat` and `package.bat`, so there is no duplicated build logic.

```bat
clean.bat
build_all.bat
```

The result:

```text
bin\Release\PJ64Plus.exe
bin\Release\Setup PJ64Plus.exe
Package\PJ64Plus-Win32.zip
Package\PJ64Plus-Covers.zip
```

`package.bat` can also be used on its own; without an argument it packages the current platform
(`package.bat Win32`). It creates a standalone folder under `Package\` with the EXE, `Config`,
`Plugin`, `Lang`, `Scripts` and empty `Save`/`Logs`/`Screenshots`/`Textures` folders, then zips
that folder.

## Configuration and data

- `Config\Project64.cfg` — settings, created on first start
- `Config\Covers\` — cover art and its caches
- `Config\Cheats\`, `Config\Enhancements\` — cheat and enhancement files
- `Save\`, `Screenshots\`, `Logs\`, `Textures\` — user data
- `Lang\*.pj.Lang` — language files

## Licenses

PJ64+ and the Project64 core are licensed under the GNU GPL v2; see `license.md`.

- **GLideN64** — GPLv2, vendored and modified by this project; see
  `Source\GLideN64\VENDORED.md`.
- **SDL** — zlib license.
- **Play typeface** — SIL Open Font License 1.1; see
  `Source\Project64\UserInterface\Fonts\OFL.txt`.
- **Lucide icons** — ISC license; `search` and `x` are additionally derived from Feather (MIT);
  see `Source\Project64\UserInterface\Icons\LICENSE-Lucide.txt`.

If you redistribute a build, make the corresponding source code available; the GPLv2 requires
that when distributing.

## Credits

None of this would exist without Project64. Our thanks go to the original Project64 developers
and to everyone who has contributed to the core, plugins, documentation and compatibility
database over the years.

Honorable mentions: Jabo, Smiff, Gent, Jahra!n, Witten, RadeonUser, Azimer, Shygoo, Frank,
LuigiBlood, theboy181, Gonetz, BlueToonYoshi, Kimbjo, Melchior, retroben, AIO and krom.
