; Windows installer for Swarana (Inno Setup 6). Built by CI:  iscc /DAppVersion=1.1.1 /DArtefacts=<path> installer\Swarana.iss
#ifndef AppVersion
  #define AppVersion "1.1.1"
#endif
#ifndef Artefacts
  #define Artefacts "..\build\Tanpura_artefacts\Release"
#endif
[Setup]
AppId={{6D1B6E0B-5A47-4B1B-9C6E-5A3A52B4F0C1}
AppName=Swarana
AppVersion={#AppVersion}
AppPublisher=Sanjay Ramakrishnan
SetupIconFile=..\Assets\swarana.ico
DefaultDirName={autopf}\Swarana
DefaultGroupName=Swarana
OutputDir=..\dist
OutputBaseFilename=Swarana-{#AppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName=Swarana

[Types]
Name: "full"; Description: "Full installation (VST3 plugin + Standalone app)"
Name: "custom"; Description: "Custom"; Flags: iscustom
[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone app"; Types: full

[Files]
Source: "{#Artefacts}\VST3\Swarana.vst3\*"; DestDir: "{commoncf64}\VST3\Swarana.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion createallsubdirs
Source: "{#Artefacts}\Standalone\Swarana.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\Swarana"; Filename: "{app}\Swarana.exe"; Components: standalone
Name: "{group}\Uninstall Swarana"; Filename: "{uninstallexe}"
