#ifndef AppVersion
  #error AppVersion is required
#endif
#ifndef Payload
  #error Payload must point to a deployed Windows runtime directory
#endif

[Setup]
AppId=OutlawForgeNative
AppName=Outlaw Forge Native
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
VersionInfoProductVersion={#AppVersion}.0
AppPublisher=Outlaw Exotix
DefaultDirName={localappdata}\Programs\Outlaw Forge Native
DefaultGroupName=Outlaw Forge Native
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputBaseFilename=OutlawForgeNative-{#AppVersion}-win-x64-Setup
SetupIconFile=..\resources\outlaw-forge.ico
UninstallDisplayIcon={app}\outlaw-forge-native.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no

[Files]
Source: "{#Payload}\*"; DestDir: "{app}"; Excludes: "native-*-tests.exe"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\THIRD_PARTY_LICENSE-Manifold.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Outlaw Forge Native"; Filename: "{app}\outlaw-forge-native.exe"

[Run]
Filename: "{app}\outlaw-forge-native.exe"; Description: "Launch Outlaw Forge Native"; Flags: nowait postinstall skipifsilent
