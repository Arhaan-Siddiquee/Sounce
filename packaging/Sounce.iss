[Setup]
AppId=dev.sounce.studio
AppName=Sounce
AppVersion=0.1.0
AppVerName=Sounce 0.1.0 Preview
AppPublisher=Sounce
AppPublisherURL=https://github.com/Arhaan-Siddiquee/Sounce
DefaultDirName={localappdata}\Programs\Sounce
DefaultGroupName=Sounce
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=..\out
OutputBaseFilename=Sounce-0.1.0-Windows-x64-Setup
UninstallDisplayIcon={app}\Sounce.exe
VersionInfoVersion=0.1.0.0
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
DisableProgramGroupPage=yes
UsePreviousAppDir=yes
[Files]
Source: "..\stage\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Icons]
Name: "{userprograms}\Sounce\Sounce"; Filename: "{app}\Sounce.exe"
Name: "{userprograms}\Sounce\Uninstall Sounce"; Filename: "{uninstallexe}"
[Run]
Filename: "{app}\Sounce.exe"; Description: "Launch Sounce"; Flags: nowait postinstall skipifsilent
