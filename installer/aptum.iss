; Built by CI: iscc /DAppVersion=x.y.z installer\aptum.iss
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#define Art "..\build\Aptum_artefacts\Release"

[Setup]
AppId={{6B1F2A4E-7C3D-4E58-9A21-0A97D0000001}
AppName=Aptum
AppVersion={#AppVersion}
AppPublisher=Gargoyle
DefaultDirName={commoncf64}
DisableDirPage=yes
DisableProgramGroupPage=yes
Uninstallable=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=..
OutputBaseFilename=Aptum-Windows-Installer
Compression=lzma2
SolidCompression=yes

[Types]
Name: "full"; Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom
Name: "clap"; Description: "CLAP plugin"; Types: full custom
Name: "presets"; Description: "Factory presets (Documents\Gargoyle\Aptum\Presets)"; Types: full custom

[Files]
Source: "{#Art}\VST3\Aptum.vst3\*"; DestDir: "{commoncf64}\VST3\Aptum.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion
Source: "{#Art}\CLAP\Aptum.clap"; DestDir: "{commoncf64}\CLAP"; Components: clap; Flags: ignoreversion
Source: "..\Presets\*"; DestDir: "{userdocs}\Gargoyle\Aptum\Presets"; Components: presets; Flags: recursesubdirs createallsubdirs ignoreversion onlyifdoesntexist uninsneveruninstall
