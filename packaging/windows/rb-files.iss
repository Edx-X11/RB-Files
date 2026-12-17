; RB-Files installer for Windows 10 and 11 (Inno Setup 6). Built by .github/workflows/release.yml:
;   iscc /DAppVersion=0.1.42 /DSourceDir=..\..\dist\rb-files-0.1.42-windows-x64 /DOutputDir=..\..\out packaging\windows\rb-files.iss
; Installs for you alone (no admin needed) or for everyone on the PC; upgrades in place; uninstalls from Settings > Apps.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #error Pass /DSourceDir=<the folder windeployqt filled>
#endif
#ifndef OutputDir
  #define OutputDir "out"
#endif

[Setup]
AppId={{07E10CF6-0244-45EE-B3F8-16D32626E17F}
AppName=RB-Files
AppVersion={#AppVersion}
AppVerName=RB-Files {#AppVersion}
AppPublisher=RBIndustries (E_DX)
AppPublisherURL=https://etworks.xyz/
AppSupportURL=https://github.com/Edx-X11/RB-Files/issues
AppUpdatesURL=https://github.com/Edx-X11/RB-Files/releases
AppCopyright=MIT licence
VersionInfoVersion={#AppVersion}
VersionInfoProductName=RB-Files
DefaultDirName={autopf}\RB-Files
DefaultGroupName=RB-Files
DisableProgramGroupPage=yes
; "Only for me" needs no admin; "For everyone" asks for it
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
LicenseFile=..\..\LICENSE
SetupIconFile=..\..\data\rb-files.ico
UninstallDisplayIcon={app}\rb-files.exe
UninstallDisplayName=RB-Files
WizardStyle=modern
WizardImageFile=wizard.bmp,wizard-200.bmp
WizardSmallImageFile=wizard-small.bmp,wizard-small-200.bmp
OutputDir={#OutputDir}
OutputBaseFilename=rb-files-{#AppVersion}-windows-x64-setup
Compression=lzma2/max
SolidCompression=yes
CloseApplications=yes
ChangesAssociations=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "contextmenu"; Description: "Add ""Open in RB-Files"" when you right-click a folder or a drive"; GroupDescription: "Explorer:"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\RB-Files"; Filename: "{app}\rb-files.exe"; Comment: "A file manager in E_DX Rose that checks RBI crates"
Name: "{autodesktop}\RB-Files"; Filename: "{app}\rb-files.exe"; Tasks: desktopicon

[Registry]
; so Win+R "rb-files" starts it
Root: HKA; Subkey: "Software\Microsoft\Windows\CurrentVersion\App Paths\rb-files.exe"; ValueType: string; ValueData: "{app}\rb-files.exe"; Flags: uninsdeletekey
; right-click a folder or a drive: Open in RB-Files (Windows 11 lists it under "Show more options")
Root: HKA; Subkey: "Software\Classes\Directory\shell\RBFiles"; ValueType: string; ValueData: "Open in RB-Files"; Flags: uninsdeletekey; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\shell\RBFiles"; ValueType: string; ValueName: "Icon"; ValueData: "{app}\rb-files.exe"; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\shell\RBFiles\command"; ValueType: string; ValueData: """{app}\rb-files.exe"" ""%1"""; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Drive\shell\RBFiles"; ValueType: string; ValueData: "Open in RB-Files"; Flags: uninsdeletekey; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Drive\shell\RBFiles"; ValueType: string; ValueName: "Icon"; ValueData: "{app}\rb-files.exe"; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Drive\shell\RBFiles\command"; ValueType: string; ValueData: """{app}\rb-files.exe"" ""%1\."""; Tasks: contextmenu

[Run]
Filename: "{app}\rb-files.exe"; Description: "{cm:LaunchProgram,RB-Files}"; Flags: nowait postinstall skipifsilent
