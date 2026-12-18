# Building PJ64+

PJ64+ is built from the repository root on Windows with one script:

```bat
build_source.bat
```

It builds the Release configuration and produces portable ZIP packages and (optionally) platform-specific installers (Win32/x64). Cover art is deliberately not part of the build. The
script is self-contained; no other build scripts are needed.

Supported platforms: **Win32** and **x64** (both can be built from this branch). The vendored GLideN64 and SDL sources are part
of the tree, so no submodules or extra downloads are needed.

## Usage

```bat
build_source.bat [win32^|x64^|all] [-installer] [-nopackage]
```

- `win32` / `x64` / `all` — select platform(s) (default: `all`, builds Win32 + x64)
- `-installer` — also build the Inno Setup installer for the selected platform(s)
- `-nopackage` — build only, do not create portable ZIP packages

## Requirements

| Requirement | Notes |
|-------------|-------|
| Windows 10 or 11 (64-bit) | Required to build; the produced binaries can be Win32 or x64 depending on the selected platform. |
| Visual Studio 2022 or Build Tools 2022 | Install the **Desktop development with C++** workload. The build uses the MSVC v143 toolset and the Windows 10/11 SDK that come with it. |
| Git for Windows, on `PATH` | Used to stamp the build number, commit hash and dirty flag into the binaries. Without Git metadata the version falls back to build 9999. |
| Inno Setup 5 | Only needed when using `-installer`. The compiler is bundled in `Bin\Inno Setup`; nothing needs to be installed. |
| 7-Zip | Optional. Used to create the ZIP files when `7z.exe` is on `PATH` or in `C:\Program Files\7-Zip`; otherwise PowerShell's `Compress-Archive` is used. |
| Free disk space | A few GB for `build\`, `Bin\` and `Package\`. |

## What the build does

1. **Checks the environment.** Locates Visual Studio, MSBuild and `vcvarsall.bat`, checks
   the project files and the vendored GLideN64/SDL sources (and the bundled Inno
   Setup compiler when `-installer` is used).
2. **Stamps the version.** Builds `UpdateVersion.exe` and runs it from the pre-build steps
   to generate each `Version.h` from its `Version.h.in` using Git: commit count, full and
   short hash, and the dirty flag.
3. **Builds the emulator and plugins (per platform).** For each selected platform (`Win32` and/or `x64`) it compiles
   `Project64.vcxproj` plus Project64-Audio, Project64-Video, Project64-RSP, Project64-Input, NRage, GLideN64 and the GLideN64 translations.
4. **Builds the installer (optional).** When `-installer` is passed, compiles `Source\Installer\Installer.iss` with the bundled
   Inno Setup compiler per selected platform; the installer version is read from the freshly built executable.
5. **Packages.** Builds the portable folder and ZIP per platform. 7-Zip is used when available;
   otherwise the ZIP is created with PowerShell. Only `Config\Covers\README.txt` is copied
   into the package; cover images are never distributed.
6. **Verifies.** Confirms that the required plugins and expected build outputs exist.

Projects are built one after another on purpose: several pre-build steps run
`UpdateVersion.exe`, and a parallel project build can try to replace that executable while
it is still in use. Compilation inside a project still uses multiple cores.

## Output

Per platform (example version tag `v4.5.1-54-g3e229bc`):

```text
Bin\Win32\Release\PJ64Plus.exe                              32-bit emulator
Bin\x64\Release\PJ64Plus.exe                                64-bit emulator (x64 recompiler build)
Package\PJ64Plus-Win32_<version>.zip                        portable ZIP (Win32)
Package\PJ64Plus-x64_<version>.zip                          portable ZIP (x64)
Bin\Win32\Release\Setup_PJ64Plus_Win32_v<version>.exe       installer (Win32, when built with -installer)
Bin\x64\Release\Setup_PJ64Plus_x64_v<version>.exe           installer (x64, when built with -installer)
```

The version tag in package names is read from the built executable (`git describe`-style), so
file names follow the program version automatically.

Each portable ZIP contains the executable, `Config`, `Plugin`, `Lang`, `Scripts` and empty
`Save`, `Screenshots`, `Logs` and `Textures` folders. Caches, shader caches and
machine-specific plugin settings are deliberately left out. The installers install the
same runtime files and creates empty `Config\Covers` folders. Neither contains cover art:
copyrighted box and title art is not distributed with the repository or the releases.

## Version information

The executable does not use a hand-maintained build number. `UpdateVersion.exe` fills in:

- `VERSION_BUILD` â€” `git rev-list --count HEAD`, the number of commits
- `GIT_VERSION` â€” the short hash, with a `Dirty` suffix when `git diff` is not empty
- `GIT_REVISION` and `GIT_REVISION_SHORT` â€” the full and short hash

These values appear in the window title and the About dialog. Building from a source
archive without `.git` produces build 9999 and an empty hash, so use a Git clone for a
release build.

## Rebuilding from scratch

The build is incremental. For a full rebuild, close PJ64+ and run:

```bat
clean.bat
build_source.bat
```

`clean.bat` removes `build\`, `Package\`, the generated executables and symbol data,
freshly built plugins, GLideN64, and the runtime caches. It keeps the source, `Config`,
`Lang` and the committed pre-built plugins (Jabo's Direct3D8 and DirectSound). It refuses
to run while `PJ64Plus.exe` is open.

The configuration in the source tree is never overwritten. When `Config\Project64.cfg` is
missing, the first build copies `Config\Project64.cfg.development` in its place, so a
fresh clone starts with working plugin and save paths.

## Troubleshooting

| Message or symptom | Fix |
|--------------------|-----|
| `Visual Studio with the C++ toolset was not found` | Install Visual Studio 2022 or Build Tools with the Desktop development with C++ workload. |
| `MSBuild.exe was not found` or `vcvarsall.bat was not found` | Repair the Visual Studio installation and make sure the C++ workload is selected. |
| `Inno Setup not found` | Restore `Bin\Inno Setup` from the repository; the compiler is tracked there. |
| `Missing plugin` | A build stage did not complete. Fix the error above it and run the build again. |
| `LNK1104` or `could not copy` | `PJ64Plus.exe` is still running, or a file is locked. Close it and rebuild. |
| Title shows build 9999 or an empty Git hash | Build from a Git clone with Git on `PATH`. |

## Source layout

```text
Source\Project64\        shell, library view and dialogs
Source\Project64-core\   emulation core and settings
Source\Project64-audio\  Project64-Audio plugin
Source\Project64-video\  Project64 Video plugin
Source\Project64-input\  Project64-Input plugin
Source\nragev20\         NRage input plugin
Source\RSP\              RSP plugin
Source\GLideN64\         vendored GLideN64 and ts2lang
Source\Installer\        Inno Setup script and project
Source\UpdateVersion\    version stamping tool
external\sdl\            vendored SDL
Bin\Inno Setup\          bundled Inno Setup compiler
Config\, Lang\, Scripts\ runtime data
```






