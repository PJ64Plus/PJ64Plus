#define BaseDir ExtractFilePath(ExtractFilePath(ExtractFilePath(SourcePath)))
#ifndef Platform
  #define Platform "Win32"
#endif
#ifndef Configuration
  #define Configuration "Release"
#endif
#define ExeName "PJ64Plus.exe"
#if Platform == "x64"
  #define AppName "PJ64+ (64-bit)"
  #define AppIdSuffix "x64"
  #define ArchAllowed "x64"
  #define ArchInstall "x64"
  #define DefaultDir "{pf}\PJ64Plus"
  #define PlatformName "x64"
#else
  #define AppName "PJ64+ (32-bit)"
  #define AppIdSuffix "Win32"
  #define ArchAllowed "x86 x64"
  #define ArchInstall ""
  #define DefaultDir "{pf}\PJ64Plus"
  #define PlatformName "Win32"
#endif
#define ExePath BaseDir + "\Bin\" + Platform + "\" + Configuration + "\" + ExeName
#define FullVersion GetFileVersion(ExePath)
#define Major 0
#define Minor 0
#define Revision 0
#define Build 0
#define Unused ParseVersion(ExePath, Major, Minor, Revision, Build)
#define AppVersion Str(Major) + "." + Str(Minor) + "." + Str(Revision)
#define ShortVersion AppVersion
#define VersionTag "v" + ShortVersion

[Setup]
AppId={{C1ABEC35-2D15-45F0-999C-12D47CDA8A9D}-{#AppIdSuffix}}
AppName={#AppName}
AppVersion={#AppVersion}
DefaultDirName={#DefaultDir}
VersionInfoVersion={#AppVersion}.0
VersionInfoDescription=Installation Setup of {#AppName} {#ShortVersion}
AppPublisher=PJ64+
AppPublisherURL=https://pj64plus.github.io
AppSupportURL=https://pj64plus.github.io
AppUpdatesURL=https://github.com/PJ64Plus/PJ64Plus
OutputDir={#BaseDir}\Package
OutputBaseFilename=Setup_PJ64Plus_{#PlatformName}_{#VersionTag}
Compression=lzma2/ultra64
WizardImageFile=installer_sidebar.bmp
WizardSmallImageFile=PJ64Plus.bmp
DisableProgramGroupPage=yes
DisableReadyPage=yes
Uninstallable=not IsTaskSelected('portablemode')
UninstallDisplayIcon={uninstallexe}
SetupIconFile={#BaseDir}\Source\Project64\UserInterface\Icons\pj64plus.ico
ArchitecturesAllowed={#ArchAllowed}
#if ArchInstall != ""
ArchitecturesInstallIn64BitMode={#ArchInstall}
#endif

[Run]
Filename: "{app}\{#ExeName}"; Description: "{cm:LaunchProgram,{#StringChange('PJ64+', '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[Files]
Source: "{#BaseDir}\Bin\{#Platform}\{#Configuration}\{#ExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BaseDir}\Config\Video.rdb"; DestDir: "{app}\Config"
Source: "{#BaseDir}\Config\Audio.rdb"; DestDir: "{app}\Config"
Source: "{#BaseDir}\Config\Cheats\*.cht"; DestDir: "{app}\Config\Cheats"
Source: "{#BaseDir}\Config\Enhancements\*.enh"; DestDir: "{app}\Config\Enhancements"
Source: "{#BaseDir}\Config\Project64.rdb"; DestDir: "{app}\Config"
Source: "{#BaseDir}\Config\Project64.rdx"; DestDir: "{app}\Config"
Source: "{#BaseDir}\Lang\*.pj.Lang"; DestDir: "{app}\Lang"
Source: "{#BaseDir}\Plugin\{#Platform}\Audio\Jabo_Dsound.dll"; DestDir: "{app}\Plugin\Audio"; Flags: skipifsourcedoesntexist
Source: "{#BaseDir}\Plugin\{#Platform}\Audio\Project64-Audio.dll"; DestDir: "{app}\Plugin\Audio"
Source: "{#BaseDir}\Plugin\{#Platform}\GFX\Jabo_Direct3D8.dll"; DestDir: "{app}\Plugin\GFX"; Flags: skipifsourcedoesntexist
Source: "{#BaseDir}\Plugin\{#Platform}\GFX\Project64-Video.dll"; DestDir: "{app}\Plugin\GFX"
Source: "{#BaseDir}\Plugin\{#Platform}\GFX\GLideN64\GLideN64.dll"; DestDir: "{app}\Plugin\GFX\GLideN64"
Source: "{#BaseDir}\Plugin\{#Platform}\GFX\GLideN64\GLideN64.custom.ini"; DestDir: "{app}\Plugin\GFX\GLideN64"; Flags: skipifsourcedoesntexist
Source: "{#BaseDir}\Plugin\{#Platform}\GFX\GLideN64\translations\*"; DestDir: "{app}\Plugin\GFX\GLideN64\translations"; Flags: recursesubdirs skipifsourcedoesntexist
Source: "{#BaseDir}\Plugin\{#Platform}\Input\PJ64_NRage.dll"; DestDir: "{app}\Plugin\Input"
Source: "{#BaseDir}\Plugin\{#Platform}\Input\Project64-Input.dll"; DestDir: "{app}\Plugin\Input"
Source: "{#BaseDir}\Plugin\{#Platform}\RSP\Project64-RSP.dll"; DestDir: "{app}\Plugin\RSP"
Source: "{#BaseDir}\Scripts\example.js"; DestDir: "{app}\Scripts"
Source: "{#BaseDir}\apidoc.htm"; DestDir: "{app}"
Source: "{#BaseDir}\license.md"; DestDir: "{app}"
Source: "{#BaseDir}\Source\GLideN64\Source\LICENSE"; DestDir: "{app}\licenses"; DestName: "GLideN64-LICENSE.txt"
Source: "{#BaseDir}\external\sdl\LICENSE.txt"; DestDir: "{app}\licenses"; DestName: "SDL-LICENSE.txt"

[Dirs]
Name: "{app}\Config"; Permissions: everyone-full
Name: "{app}\Config\Cheats-User"; Permissions: everyone-full
Name: "{app}\Config\Covers\title_covers"; Permissions: everyone-full
Name: "{app}\Config\Covers\box_covers"; Permissions: everyone-full
Name: "{app}\Logs"; Permissions: everyone-full
Name: "{app}\Save"; Permissions: everyone-full
Name: "{app}\Screenshots"; Permissions: everyone-full
Name: "{app}\Textures"; Permissions: everyone-full
Name: "{app}\Plugin\GFX\GLideN64"; Permissions: everyone-full

[Icons]
Name: "{commondesktop}\{#AppName}"; Filename: "{app}\{#ExeName}"; Tasks: desktopicon
Name: "{commonprograms}\{#AppName}\{#AppName}"; Filename: "{app}\{#ExeName}"
Name: "{commonprograms}\{#AppName}\Uninstall {#AppName}"; Filename: "{uninstallexe}"; Parameters: "/LOG"; Flags: createonlyiffileexists
Name: "{commonprograms}\{#AppName}\GitHub"; Filename: "https://github.com/PJ64Plus/PJ64Plus"

[Tasks]
Name: desktopicon; Description: "Create a &desktop icon"
Name: portablemode; Description: "&Portable Mode"; Flags: unchecked


