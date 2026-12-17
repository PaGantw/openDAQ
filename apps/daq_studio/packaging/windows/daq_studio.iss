; Inno Setup script for DAQ Studio. Built by package.ps1 with /DAppVersion=... /DSourceDir=... /DOutputDir=...
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #error SourceDir is not set
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif

[Setup]
AppId={{6D7B0E3A-5E51-4B64-9C0B-DA95D0D1F5A1}
AppName=DAQ Studio
AppVersion={#AppVersion}
AppPublisher=DAQ Studio
DefaultDirName={autopf}\DAQ Studio
DefaultGroupName=DAQ Studio
UninstallDisplayIcon={app}\daq_studio.exe
OutputDir={#OutputDir}
OutputBaseFilename=DAQ-Studio-{#AppVersion}-setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequiredOverridesAllowed=dialog
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\DAQ Studio"; Filename: "{app}\daq_studio.exe"
Name: "{autodesktop}\DAQ Studio"; Filename: "{app}\daq_studio.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\daq_studio.exe"; Description: "Start DAQ Studio"; Flags: nowait postinstall skipifsilent
