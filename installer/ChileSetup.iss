#ifndef SourceDir
  #error SourceDir must be provided by Build-ChileInstaller.ps1
#endif

#ifndef OutputDir
  #error OutputDir must be provided by Build-ChileInstaller.ps1
#endif

#define AppName "Chile"
#define AppVersion "1.1.5"

[Setup]
AppId={{7B39ED39-B14E-48C1-890A-2E1594F2D01B}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Chile
DefaultDirName={localappdata}\Programs\Chile
DefaultGroupName=Chile
PrivilegesRequired=lowest
ArchitecturesInstallIn64BitMode=x64compatible
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=ChileSetup
Compression=lzma2/normal
SolidCompression=yes
WizardStyle=modern
SetupIconFile=..\chile_ui\icon.ico
UninstallDisplayIcon={app}\Release\Chile.exe

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Chile"; Filename: "{app}\Release\Chile.exe"; WorkingDir: "{app}\Release"; IconFilename: "{app}\Release\Chile.exe"
Name: "{autodesktop}\Chile"; Filename: "{app}\Release\Chile.exe"; WorkingDir: "{app}\Release"; IconFilename: "{app}\Release\Chile.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Release\Chile.exe"; Description: "Launch Chile"; WorkingDir: "{app}\Release"; Flags: postinstall nowait skipifsilent
