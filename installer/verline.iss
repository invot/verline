#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
[Setup]
AppId={{3F1B7C2A-9D84-4E61-A7B3-6C0E5D2F8A14}
AppName=verline
AppVersion={#AppVersion}
AppPublisher=Cdbx
DefaultDirName={autopf}\verline
DefaultGroupName=verline
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=verline-{#AppVersion}-windows-x64-setup
SetupIconFile=..\Source\platform\app.ico
UninstallDisplayIcon={app}\verline.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
[Components]
Name: "vst3"; Description: "VST3 audio effect"; Types: full compact custom; Flags: fixed
Name: "standalone"; Description: "Standalone app"; Types: full custom
[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked; Components: standalone
[Files]
Source: "..\dist\verline.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: standalone
Source: "..\dist\verline.vst3\*"; DestDir: "{commoncf64}\VST3\verline.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs; Components: vst3
Source: "..\docs\QUICKSTART.txt"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{group}\verline"; Filename: "{app}\verline.exe"; Components: standalone
Name: "{autodesktop}\verline"; Filename: "{app}\verline.exe"; Tasks: desktopicon; Components: standalone
[Run]
Filename: "{app}\verline.exe"; Description: "Launch verline"; Flags: nowait postinstall skipifsilent; Components: standalone
