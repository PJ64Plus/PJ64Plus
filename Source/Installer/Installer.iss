#define BaseDir ExtractFilePath(ExtractFilePath(ExtractFilePath(SourcePath)))
#define AppVersion GetFileVersion(BaseDir + "\Bin\" + Configuration + "\PJ64Plus.exe")
#define ShortVersion Copy(AppVersion, 1, RPos(".", AppVersion) - 1)
#define VersionTag "v" + ShortVersion

[Setup]
AppId={{C1ABEC35-2D15-45F0-999C-12D47CDA8A9D}
AppName=PJ64+
AppVersion={#AppVersion}
DefaultDirName={pf32}\PJ64Plus
VersionInfoVersion={#AppVersion}
VersionInfoDescription=Installation Setup of PJ64+ {#ShortVersion}
AppPublisher=PJ64+
AppPublisherURL=https://pj64plus.github.io
AppSupportURL=https://pj64plus.github.io
AppUpdatesURL=https://github.com/PJ64Plus/PJ64Plus
OutputDir={#BaseDir}\Bin\{#Configuration}
OutputBaseFilename=Setup_PJ64Plus_{#VersionTag}
Compression=lzma2/ultra64
WizardImageFile=installer_sidebar.bmp
WizardSmallImageFile=PJ64Plus.bmp
DisableProgramGroupPage=yes
DisableReadyPage=yes
Uninstallable=not IsTaskSelected('portablemode')
UninstallDisplayIcon={uninstallexe}
SetupIconFile={#BaseDir}\Source\Project64\UserInterface\Icons\pj64plus.ico

[Run]
Filename: "{app}\PJ64Plus.exe"; Description: "{cm:LaunchProgram,{#StringChange('PJ64+', '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[Files]
Source: "{#BaseDir}\Bin\{#Configuration}\PJ64Plus.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BaseDir}\Config\Video.rdb"; DestDir: "{app}\Config"
Source: "{#BaseDir}\Config\Audio.rdb"; DestDir: "{app}\Config"
Source: "{#BaseDir}\Config\Cheats\*.cht"; DestDir: "{app}\Config\Cheats"
Source: "{#BaseDir}\Config\Enhancements\*.enh"; DestDir: "{app}\Config\Enhancements"
Source: "{#BaseDir}\Config\Project64.rdb"; DestDir: "{app}\Config"
Source: "{#BaseDir}\Config\Project64.rdx"; DestDir: "{app}\Config"
Source: "{#BaseDir}\Lang\*.pj.Lang"; DestDir: "{app}\Lang"
Source: "{#BaseDir}\Plugin\Audio\Jabo_Dsound.dll"; DestDir: "{app}\Plugin\Audio"
Source: "{#BaseDir}\Plugin\Audio\Project64-Audio.dll"; DestDir: "{app}\Plugin\Audio"
Source: "{#BaseDir}\Plugin\GFX\Jabo_Direct3D8.dll"; DestDir: "{app}\Plugin\GFX"
Source: "{#BaseDir}\Plugin\GFX\Project64-Video.dll"; DestDir: "{app}\Plugin\GFX"
Source: "{#BaseDir}\Plugin\GFX\GLideN64\GLideN64.dll"; DestDir: "{app}\Plugin\GFX\GLideN64"
Source: "{#BaseDir}\Plugin\GFX\GLideN64\GLideN64.custom.ini"; DestDir: "{app}\Plugin\GFX\GLideN64"; Flags: skipifsourcedoesntexist
Source: "{#BaseDir}\Plugin\GFX\GLideN64\translations\*"; DestDir: "{app}\Plugin\GFX\GLideN64\translations"; Flags: recursesubdirs skipifsourcedoesntexist
Source: "{#BaseDir}\Plugin\Input\PJ64_NRage.dll"; DestDir: "{app}\Plugin\Input"
Source: "{#BaseDir}\Plugin\Input\Project64-Input.dll"; DestDir: "{app}\Plugin\Input"
Source: "{#BaseDir}\Plugin\RSP\RSP 1.7.dll"; DestDir: "{app}\Plugin\RSP"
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
Name: "{commondesktop}\PJ64+"; Filename: "{app}\PJ64Plus.exe"; Tasks: desktopicon
Name: "{commonprograms}\PJ64+\PJ64+"; Filename: "{app}\PJ64Plus.exe"
Name: "{commonprograms}\PJ64+\Uninstall PJ64+"; Filename: "{uninstallexe}"; Parameters: "/LOG"; Flags: createonlyiffileexists
Name: "{commonprograms}\PJ64+\GitHub"; Filename: "https://github.com/PJ64Plus/PJ64Plus"

[Tasks]
Name: desktopicon; Description: "Create a &desktop icon"
Name: portablemode; Description: "&Portable Mode"; Flags: unchecked
