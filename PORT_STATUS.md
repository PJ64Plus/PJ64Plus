# Port-status — Shell64 GUI op Release 3.0.1 (vervolgpunt)

Datum: do 3 dec 2026 (avond). Branch: `shell64-release` (off `Release`, commit `2df34341`).

Doel: de Shell64-GUI + "verwijder donate" overzetten op de officiële Project64 Release 3.0.1,
zónder de buggy core-experimenten van de fork-`develop`.

## Hoe bouwen (belangrijk!)

De Release-solution target `v143_xp` (XP-toolset), die op deze machine **niet** geïnstalleerd is.
Er is wél VS2022 BuildTools (v143 = 14.44). Bouw daarom met een expliciete toolset-override:

```bat
"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" ^
  "D:\AI\projects\project64_release\Project64.sln" ^
  /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /m /v:minimal /nologo
```

Voor alleen het UI-project: vervang `Project64.sln` door `Source\Project64\Project64.vcxproj`.

## Al gedaan

### 1. "Verwijder donate" — klaar en eerder geverifieerd compilerend
- Verwijderd: `.github/FUNDING.yml`, `ProjectSupport.*`, `SupportWindow.*`, `SupportEnterCode.*`,
  `SettingsPage-GameBrowser.*`.
- Taal: `Multilanguage.h`, `Multilanguage/Language.cpp`, alle `Lang/*.pj.Lang` (163 regels).
- Code: `UserInterface.h`, `MainMenu.h/.cpp`, `About.h/.cpp`, `MainWindow.h`, `main.cpp`,
  `UISettings.h/.cpp`, `RomBrowser.cpp` (nag-window), `Project64.vcxproj(.filters)`,
  `UIResources.rc`, `resource.h`, Android (`LanguageStringID.java`, `UISettings.h/.cpp`,
  `GalleryActivity.java`).

### 2. Nieuwe GUI-bestanden — gekopieerd
- `Shell64.cpp/.h`, `ThemeColors.h`, `SHELL64.md`, covers (`Config/Covers`, 746 PNG's),
  iconen (`Icons/*.ico`, `P64Plus_Logo_side.png`), bitmaps (AboutScreenLogo).

### 3. N64Image cover-loader (minimaal)
- Nieuwe minimale `Debugger/ScriptAPI/N64Image.h` (alleen `CN64Image::ReadPNG/WritePNG` + enum).
- Bestaande `N64Image_PNG.cpp` (met `png_set_add_alpha`-fix) — zit in vcxproj + filters.

### 4. Kleine GUI-deltas toegepast (op Release-versies)
`Notification.*`, `RomInformation.*`, `SettingsConfig.cpp`, `WelcomeScreen.*`,
`wtl-BitmapPicture.cpp`, `Settings/SettingsPage.h`, `About.*`, `Settings/UISettings.*`
(incl. nieuwe `UserInterface_ShellViewMode/RegionFilter/CoverStyle/Section`), `main.cpp`,
`.gitignore`.

### 5. Grote bestanden (develop-versie overgenomen + drift gefixt)
- `MainWindow.h`: Shell64-members, menu-/thema-methoden, `CShell64`, `WM_SHELL_REFRESH`,
  `WINDOWPLACEMENT`, `Resize(WPARAM,...)` + `MainGui_Proc(...,WPARAM,LPARAM)`.
- `MainWindow.cpp`: develop-versie (2210 regels); drift weggehaald: `TraceVideoPlugin`→`TraceGFXPlugin`,
  `Control()->WM_KillFocus`-blok, `case WM_JSAPI_ACTION`-blok, muis/`g_DebugSettings`-hooks.
- `RomBrowser.cpp/.h`: develop-versie (uitgekleed tot shim); `CPath::NormalizePath` fix
  (chained → gesplitst, Release's `NormalizePath` is `void`).
- `MainMenu.cpp`: GUI-delta (`RestoreShellWindowSize`, `ResetRomBrowserColomuns` weg,
  `RomBrowserVisible` weg, `RomList = !CPURunning`, fullscreen-reorder).

### 6. Shell64-API-afhankelijkheden geport
- `CRomList::ROM_INFO::Version` (uint8_t) toegevoegd in `RomList.h` + ingevuld in `RomList.cpp`
  (`*(RomData + 0x3C)`, sentinel `0xFF`).
- `SupportFile_SettingsDirectory` toegevoegd: `SettingsID.h` enum + `Settings.cpp` registratie
  (`CSettingTypeTempString("")`) + berekening in `SettingsType-Application.cpp::Initialize()`.

## Nog te doen (vervolgpunt)

1. ✅ **`Source\Project64\Project64.vcxproj` bouwt volledig** (compileert + linkt → `bin\Release\Project64.exe`).
   Alleen een onschuldige warning (C4459 'Selection' in `ThemeColors.h`).
2. **Volledige `Project64.sln` bouwen** (alle projecten). Opgelet: de Android/Installer-projecten
   targeten mogelijk `v143_xp` en bouwen dan niet zonder die toolset — niet relevant voor de Windows-GUI.
3. **Runtime-controle**: Shell64 start, covers laden, donkere thema's werken, donate/support weg.
   (Start met `bin\Release\Project64.exe`.)

## Belangrijke inzichten / valkuilen

- Fork-`develop` (2026) en Release 3.0.1 (2021) delen **geen** voorouder, ~7000 commits verschil.
- Shell64 hing af van develop-subsystemen (N64Image, plugin-API, `ROM_INFO.Version`,
  `SupportFile_SettingsDirectory`); die zijn (minimaal) meegeport.
- De twee core-commits in de GUI-range (`e16e48b3e`, `8b03666dd`) en de top-commits
  (`4e5dbeb1e`, `0492c488b`) zijn bewust **niet** meegenomen (core, geen GUI).
- `UIResources.rc` is CP1252 (niet UTF-8) — bewerken met byte-behoudende tooling.

## Git-state

Branch `shell64-release`. Werk is nog niet gecommit bij schrijven van dit bestand; commit na het
maken van dit vervolgpunt met: `git add -A` en een duidelijke commit-message. Geen push/upload.
