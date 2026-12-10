# Changelog

PJ64+ is an independent fork of Project64 3.0.1. This file records the changes in the
fork, newest first. Features that come unchanged from the base are summarised at the end.

## 3.5.1 — first PJ64+ release

### Added

- **New library shell.** A custom-drawn browser replaces the classic `SysListView32` ROM
  list. Grid and table views share one filtered and sorted list and the same selection.
- **Grid view.** Cover tiles with title, genre, players, version, region icon and
  compatibility icon. Two densities: `Compact` and `Large`; Large scales itself so two
  full rows fit on a maximised 1080p window. The chosen density is remembered.
- **Table view.** Columns `Game`, `Version`, `Region`, `Play Time`, `Genre`, `Players`,
  `Status`, `ID`, `File` and `Fav`. Click a header to sort, click again to reverse; the
  active column and direction are marked with a teal arrow.
- **Per-game play time.** Play time is tracked automatically while a game runs and saved
  to `Config\PlayTime.ini` with a `Config\PlayTime.session` checkpoint, keyed by CRC and
  country so totals survive renaming or moving a ROM. It appears as a `Play Time` table
  column and as a clock icon on grid tiles, with the total shown as a tooltip.
- **Play Statistics dialog.** Clicking a game's play time opens a summary with Longest
  run, First run, Last run, Total play time and Launched, plus a History tab that charts
  the last 20 sessions as columns; hovering a column shows its exact duration.
- **Library, Recent and Favorites sections**, shown as tabs below the search controls.
  Recent is ordered by last played, newest first, and drops entries for ROMs that no
  longer exist.
- **Search.** Matches title, filename, full path, internal name, CartID, status, genre,
  developer, version and region. `/` focuses the field, `Esc` clears and closes it, and
  menu accelerators are ignored while typing.
- **Region filter** `ALL | USA | EU | JAPAN` with icons. It combines with the search and
  is derived from the file name, with the ROM header as fallback; unknown regions appear
  only under `ALL`.
- **Favorites.** A star in the table and to the right of each grid title adds or removes
  a game without selecting or starting it. The list is saved immediately in
  `Config\Project64.cfg`, the `Fav` column can be sorted, and the Favorites tab follows
  the active search and region filter.
- **Compatibility icons.** A check for compatible, an orange triangle for issues, a red
  circle with an X for unsupported and a grey question mark for unknown. Hovering for one
  second shows the full status text; the tooltip disappears as soon as the game changes.
- **Region icons** in the table and in the grid metadata, replacing the hand-drawn GDI
  flags. Unknown regions keep a muted dash.
- **Hover tooltips** for the view buttons, region filters, cover style toggles, section
  tabs and search clear button, shown after a one-second delay.
- **Clean display titles.** Parenthesised and bracketed release tags are stripped from
  the title shown in the shell, while region detection and cover matching keep using the
  original ROM fields.
- **Genre handling.** Detailed database genres are mapped to a small set of display
  categories, unknown genres render as a plain dash, and the 15-character genre limit
  that truncated values such as `Action-Adventure` was removed.
- **Dark theme** across the shell, menu bar, popups and status bar, using background
  `#0B0F13`, surface `#151D23`, menu/status `#10161B`, border `#2D3438`, accent
  `#35BDA9` and hover/selection `#202B34`.
- **Play typeface**, bundled with the application and loaded privately for the shell.
- **Single-colour teal menu icons** in the Lucide style, with grey variants for disabled
  entries. Menubar icons are 24 px, popup icons 20 px, the gap to the label is about 8 px,
  checked items draw a tick in the icon slot, and Debug/nested submenus stay iconless.
- **Right-aligned menu shortcuts**, measured so they no longer run into the item text.
- **Full dark theming for plugin dialogs**: graphics, audio, RSP and controller
  configuration, including custom-painted tabs, trackbars, checkboxes, mapping fields and
  buttons. The controller deadzone slider and the mapping buttons keep their dark
  appearance while scanning, dragging or changing state.
- **Themed cheats and enhancements dialogs**, including expand/collapse icons and the
  state button, plus dark settings pages.
- **4:1 header logo** (1024×256 source, 256×64 logical pixels) and a matching About
  screen. The HDPI logo source is kept for future artwork.
- **New window title** shows `PJ64+ | v<version>`, `Head: <n>`, `Git: <hash>` and
  `Build: <Clean|Dirty>`. The title falls back to plain `PJ64+` when a game closes.
- **Reworked About dialog** with the new copy, a 16 px version line, a wider layout,
  scaled logo and bold `Honorable Mentions:` and disclaimer blocks.
- **Help > GitHub**, a GitHub placeholder for the website link, and `About PJ64+` in every
  language. The old thank-you list control was removed.
- **Window behaviour**: the shell opens at 1170×702, keeps a clickable menu bar above a
  windowed game, hides the menu bar in fullscreen and returns to its previous size or
  maximised state after the game closes, including via `File > End Emulation` and `F12`.
- **Gamepad navigation** through XInput: D-pad moves, A/Start starts a game, Y switches
  views, B focuses search and Back clears the filter. Library input is ignored while a
  modal dialog is open.
- **Two cover sets**, `title_covers` and `box_covers`, selected with TITLE/BOX in the
  toolbar. Lookup tries CartID, ROM filename, RDB good name, database name, internal name
  and filename with extension, with case-insensitive fuzzy matching that ignores
  bracketed tags, punctuation, a leading `The` and word order.
- **Cover placeholder and cache**: missing art shows a placeholder letter instead of
  borrowing the other set; previews are cached per ROM filename in
  `Config\Covers.title.cache` and `Config\Covers.box.cache` and rebuilt when the set
  changes; **Options > Rebuild Cover Cache** asks for confirmation, clears both caches
  and regenerates them from the source PNGs with a progress bar.
- **Bundled GLideN64**, vendored into the source tree and built with the project. It is
  the default graphics plugin, speaks the legacy Zilmar 0x103 plugin spec for Project64
  3.0.1 compatibility, ships its translations and a `GLideN64.custom.ini` with the fork
  overrides, and is selectable from the welcome screen again.
- **Portable package** plus `build_all.bat`, which builds the Release Win32 binaries,
  installer and portable ZIP and then checks that every artefact exists. Cover art is
  not distributed, inside the repository or the releases.
- **Installer identity of its own**: `PJ64+` name and publisher, AppId
  `{C1ABEC35-2D15-45F0-999C-12D47CDA8A9D}`, default folder `{pf32}\PJ64Plus`, fixed
  `Setup_PJ64Plus_v3.5.1.exe` name and version information derived from the built
  executable; the portable ZIP is named `PJ64Plus-Win32_v3.5.1.zip`.
  PJ64+ can be installed next to Project64 without touching it.
- **Documentation**: a single English README, English cover documentation, a restyled
  JavaScript API page (`apidoc.htm`) in the shell theme with the PJ64+ icon as inline
  favicon, and changelog entries for the fork.

### Changed

- Renamed the project from the P64+ working name to **PJ64+** across the executable,
  assets, resources, language files, installer and documentation. The executable is
  `PJ64Plus.exe`.
- Renamed the Shell64 implementation and classes to PJ64Plus. User-visible strings
  changed; configuration keys and data file names keep their old names for compatibility.
- Reordered the ROM table to `Game`, `Version`, `Region`, `Play Time`, `Genre`, `Players`,
  `Status`, `ID`, `File` and `Fav`.
- Changed the grid metadata line to genre, players and version, with the region and
  compatibility icons alongside it.
- Renamed the Debugger menu to **Debug** and disabled the debugger by default; it remains
  available from the advanced settings.
- Reordered the region filter to `ALL | USA | EU | JAPAN` and reduced the top-bar filters
  to icon-only buttons with uniform sizes.
- Reduced the hover tooltip delay from two seconds to one.
- Build scripts now target the Release layout (`bin\Release` and `Plugin\`) and use the
  vendored sources with the VS2022 toolset.
- Combined the emulator build, plugins, installer and packaging into one `build_all.bat`
  for Win32. `build.bat` and `package.bat` remain available for partial builds and
  packaging; `clean.bat` still performs a full clean.
- Replaced the hand-run `rebuild-cover-cache.bat` helper with **Options > Rebuild Cover
  Cache**, which asks for confirmation, drops the in-memory thumbnails, deletes both cache
  files and regenerates them from the source PNGs with a progress bar, without leaving the
  emulator.

### Fixed

- **Language menu** did not apply the selected language: the handler looked up the item
  text by command ID in the menubar instead of the File submenu. It now resolves the
  language from the same list that builds the menu.
- **Settings pages** could draw over each other while switching tabs.
- **Controller mapping buttons** could vanish after a key scan; group boxes are now kept
  in the background and themed dialogs clip to their children.
- The **controller deadzone slider** no longer paints its classic light frame while
  dragging, and group boxes repaint cleanly when the deadzone label changes.
- **Custom-painted buttons** keep their dark face after enable/disable, focus, theme and
  system colour changes, including `WM_PRINTCLIENT` repaints.
- **Popup menu separators** use the correct background instead of a light strip.
- The **input plugin layout** now aligns the Bound Device group with the mapping groups
  and shows the teal scan frame on the field being recorded.
- **Issue statuses** in the RDB were restored after an intermediate rename, and the
  compatibility icon matcher accepts both Issues and Problems for older configs.
- **Incremental installer builds** now list the wizard bitmaps and setup icon as inputs,
  so changing artwork triggers a rebuild.
- The **application manifest** is embedded by the resource compiler, removing a
  post-link step that could race the incremental linker.
- `clean.bat` now also removes freshly built plugins, GLideN64 output and generated
  caches, and no longer tries to delete `ts2lang.exe` as a source file.

### Removed

- **Discord Rich Presence** and its settings.
- The **classic ROM browser**, the old classic view and the related toggles and settings,
  including the F9/Escape browser toggle.
- The **donate link** in the Help menu.
- The **outdated Android port** and its project files.
- **Generated runtime files from packages**: GLideN64.ini with machine-specific paths and
  GPU/driver-specific shader caches are no longer shipped; both are recreated on demand.
- The old About thank-you list control, the unused duplicate `AboutScreenLogoHDPI` bitmap
  and the obsolete `Artwork` directory.

## Project64 3.0.1 base

PJ64+ starts from Project64 3.0.1 (June 2021). The features inherited from the 3.0 line
include:

- GLideN64 available as a graphics plugin and selectable during setup.
- A new audio plugin and a new input plugin.
- Enhancements support and a rebuilt cheat system.
- Changeable defaults for new configurations.
- A unique save directory per game.
- Shygoo's debugger code (disabled by default in PJ64+).
- An FPU fix, key-assignment fixes and a large-address-aware build.
- The Windows desktop code base; the Android port is not part of PJ64+.

The original Project64 3.0 changelog is not repeated here; this file only tracks changes
made for PJ64+.
