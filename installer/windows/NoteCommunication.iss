; Note Communication Windows installer (Inno Setup 6).
; Built by .github/workflows/windows-installer.yml:
;   ISCC /DAppVersion=x.y.z /DStage=<folder with the exe, the .vst3 and docs> NoteCommunication.iss

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef Stage
  #define Stage "stage"
#endif

[Setup]
AppId={{3F8E2C71-9A4B-4D6E-B1C5-7E20D9A4F613}
AppName=Note Communication
AppVersion={#AppVersion}
AppVerName=Note Communication {#AppVersion}
AppPublisher=vfxchris581
AppPublisherURL=https://github.com/vfxchris581/Note-communication
AppSupportURL=https://github.com/vfxchris581/Note-communication/issues
DefaultDirName={autopf}\Note Communication
DefaultGroupName=Note Communication
UninstallDisplayIcon={app}\Note Communication.exe
OutputBaseFilename=NoteCommunication-{#AppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
SetupIconFile={#Stage}\NoteCommunication.ico
InfoBeforeFile={#Stage}\NOTICES.txt

[Types]
Name: "full"; Description: "VST3 plug-in and standalone application"
Name: "vst3"; Description: "VST3 plug-in only"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "Note Communication VST3 plug-in (C:\Program Files\Common Files\VST3)"; Types: full vst3 custom
Name: "app"; Description: "Note Communication standalone application"; Types: full

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut for the standalone application"; GroupDescription: "Shortcuts:"; Components: app

[Files]
Source: "{#Stage}\Note Communication.vst3\*"; DestDir: "{commoncf64}\VST3\Note Communication.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Stage}\Note Communication.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Stage}\docs\*"; DestDir: "{app}\docs"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Stage}\NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Note Communication"; Filename: "{app}\Note Communication.exe"; Components: app
Name: "{group}\Note Communication documentation"; Filename: "https://github.com/vfxchris581/Note-communication"
Name: "{group}\Uninstall Note Communication"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Note Communication"; Filename: "{app}\Note Communication.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Note Communication.exe"; Description: "Start the standalone application"; Components: app; Flags: nowait postinstall skipifsilent

; Settings, maps, presets and kits (%APPDATA%\Note Communication) belong to the user and are kept on uninstall.
