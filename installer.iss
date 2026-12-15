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
UninstallDisplayIcon={app}\Ruthless.exe
[Files]
Source: "Ruthless.exe"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{autoprograms}\Ruthless"; Filename: "{app}\Ruthless.exe"
Name: "{autodesktop}\Ruthless"; Filename: "{app}\Ruthless.exe"; Tasks: desktopicon
[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional icons:"
[Run]
Filename: "{app}\Ruthless.exe"; Description: "Launch Ruthless"; Flags: postinstall nowait skipifsilent
