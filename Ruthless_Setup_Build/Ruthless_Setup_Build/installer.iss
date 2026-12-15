[Setup]
AppId={{B92B9D3A-1B7C-4F56-9E8B-1B9E4C8A61D2}
AppName=Ruthless
AppVersion=1.0.0
AppPublisher=Ruthless
DefaultDirName={autopf}\Ruthless
DefaultGroupName=Ruthless
OutputDir=.
OutputBaseFilename=RuthlessSetup
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayIcon={app}\ruthless.exe
; The installer is built after ruthless.exe has been compiled.
[Files]
Source: "ruthless.exe"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{autoprograms}\Ruthless"; Filename: "{app}\ruthless.exe"
Name: "{autodesktop}\Ruthless"; Filename: "{app}\ruthless.exe"; Tasks: desktopicon
[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional icons:"
[Run]
Filename: "{app}\ruthless.exe"; Description: "Launch Ruthless"; Flags: postinstall nowait skipifsilent
