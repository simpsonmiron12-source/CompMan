; CompMan by OCR Audio - Windows installer (Inno Setup 6)
;
; Build:  iscc /DAppVersion=0.5.0 /DSourceDir=..\..\dist\Windows installer\windows\CompMan.iss
; (the builder's "Build Windows installer" button and the cloud build do this for you)
;
; SourceDir must contain:  CompMan.vst3\   and   CompMan.exe

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\dist\Windows"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist\Installers"
#endif

[Setup]
; Never change this AppId: Windows uses it to recognise upgrades of the same product.
AppId={{6C1F3E2A-9B47-4E8D-A0C5-0C2A0D10C0A1}
AppName=CompMan
AppVersion={#AppVersion}
AppVerName=CompMan {#AppVersion}
AppPublisher=OCR Audio
AppCopyright=Copyright (C) OCR Audio
VersionInfoVersion={#AppVersion}
VersionInfoCompany=OCR Audio
VersionInfoDescription=CompMan installer
DefaultDirName={autopf}\OCR Audio\CompMan
DefaultGroupName=OCR Audio\CompMan
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=CompMan-{#AppVersion}-Windows-Setup
SetupIconFile=compman.ico
UninstallDisplayIcon={app}\CompMan.exe
UninstallDisplayName=CompMan by OCR Audio
WizardStyle=modern
WizardImageFile=wizard_large.bmp,wizard_large_2x.bmp
WizardSmallImageFile=wizard_small.bmp,wizard_small_2x.bmp
Compression=lzma2/max
SolidCompression=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
CloseApplications=yes

[Messages]
WelcomeLabel1=Welcome to CompMan by OCR Audio
WelcomeLabel2=This will install CompMan {#AppVersion} on your computer.%n%nThe VST3 plugin goes into the standard VST3 folder, so FL Studio, Ableton Live, Cubase, Studio One, Reaper and Bitwig find it automatically.%n%nPlease close your DAW before continuing.

[Types]
Name: "full";   Description: "Full installation (recommended)"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3";       Description: "VST3 plugin  (C:\Program Files\Common Files\VST3)"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone app (use CompMan without a DAW)";       Types: full

[Files]
Source: "{#SourceDir}\CompMan.vst3\*"; DestDir: "{commoncf64}\VST3\CompMan.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\CompMan.exe";    DestDir: "{app}";                          Components: standalone; Flags: ignoreversion
Source: "..\..\docs\manual\CompMan-Manual.html"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\CompMan";           Filename: "{app}\CompMan.exe"; Components: standalone
Name: "{group}\CompMan Manual";    Filename: "{app}\CompMan-Manual.html"
Name: "{group}\Uninstall CompMan"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\CompMan.exe"; Description: "Open the CompMan standalone app now"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\CompMan.vst3"
