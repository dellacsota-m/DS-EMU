; Installeur GlassDS (Inno Setup 6) — compilé automatiquement par GitHub Actions.
; Installation par utilisateur (sans droits administrateur) : les dossiers saves / system / cores restent modifiables.
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

[Setup]
AppId={{6E4F8D0C-3B5A-4E43-9C57-5A1D0C6B1A11}
AppName=GlassDS
AppVersion={#AppVersion}
AppPublisher=GlassDS
DefaultDirName={autopf}\GlassDS
DefaultGroupName=GlassDS
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=..\installer_out
OutputBaseFilename=GlassDS-Setup
SetupIconFile=..\resources\glassds.ico
UninstallDisplayIcon={app}\GlassDS.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Tasks]
Name: "desktopicon"; Description: "Créer un raccourci sur le Bureau"; GroupDescription: "Raccourcis :"
Name: "assocnds"; Description: "Proposer GlassDS pour ouvrir les fichiers .nds (double-clic sur une ROM)"; GroupDescription: "Association de fichiers :"; Flags: unchecked

[Dirs]
Name: "{app}\saves"
Name: "{app}\system"
Name: "{app}\cores"

[Files]
Source: "..\dist\GlassDS\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{autoprograms}\GlassDS"; Filename: "{app}\GlassDS.exe"
Name: "{autodesktop}\GlassDS"; Filename: "{app}\GlassDS.exe"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "Software\Classes\.nds\OpenWithProgids"; ValueType: string; ValueName: "GlassDS.nds"; ValueData: ""; Flags: uninsdeletevalue; Tasks: assocnds
Root: HKCU; Subkey: "Software\Classes\GlassDS.nds"; ValueType: string; ValueData: "ROM Nintendo DS"; Flags: uninsdeletekey; Tasks: assocnds
Root: HKCU; Subkey: "Software\Classes\GlassDS.nds\DefaultIcon"; ValueType: string; ValueData: "{app}\GlassDS.exe,0"; Tasks: assocnds
Root: HKCU; Subkey: "Software\Classes\GlassDS.nds\shell\open\command"; ValueType: string; ValueData: """{app}\GlassDS.exe"" ""%1"""; Tasks: assocnds

[Run]
Filename: "{app}\GlassDS.exe"; Description: "Lancer GlassDS"; Flags: nowait postinstall skipifsilent
