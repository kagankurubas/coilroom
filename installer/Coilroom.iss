; Coilroom kurulum dosyasi (Inno Setup 6). UTF-8 BOM'lu kaydedin (Turkce karakterler).
;
; Derleme (once Release build):
;   iscc /DAppVersion=0.1.0 /DBuildDir=..\build\vs2026\Coilroom_artefacts\Release installer\Coilroom.iss
; CI (Ninja): /DBuildDir=..\build\ci\Coilroom_artefacts\Release
; Cikti: installer\Output\Coilroom-Setup-<surum>.exe
;
; Kurar:
;   - Coilroom.exe          -> C:\Program Files\Coilroom (Baslat menusu, istege bagli masaustu kisayolu)
;   - Coilroom.vst3 (secmeli, varsayilan acik) -> C:\Program Files\Common Files\VST3
;   - LICENSE, CREDITS.md, kabin IR lisanslari
; Kaldirirken kurdugu dosyalari siler; kullanicinin preset'lerine (%APPDATA%\Coilroom) dokunmaz.
; VST3 yerinde gelistirici symlink'i varsa (scripts/link-vst3.ps1) once link kaldirilir: [Code].

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\build\vs2026\Coilroom_artefacts\Release"
#endif

[Setup]
; AppId sabit kalmali: yeni surum eskisinin ustune kurulur, kaldirma tek kayitta kalir.
AppId={{A67DEAAE-6F50-4847-8048-541017AA1EFB}
AppName=Coilroom
AppVersion={#AppVersion}
AppVerName=Coilroom {#AppVersion}
AppPublisher=Coilroom
AppPublisherURL=https://github.com/kagankurubas/coilroom
AppSupportURL=https://github.com/kagankurubas/coilroom/issues
AppUpdatesURL=https://github.com/kagankurubas/coilroom/releases
DefaultDirName={autopf}\Coilroom
DefaultGroupName=Coilroom
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputDir=Output
OutputBaseFilename=Coilroom-Setup-{#AppVersion}
SetupIconFile={#BuildDir}\..\JuceLibraryCode\icon.ico
UninstallDisplayIcon={app}\Coilroom.exe
UninstallDisplayName=Coilroom
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
; VST3 klasoru (Common Files) yonetici yetkisi ister.
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "tr"; MessagesFile: "compiler:Languages\Turkish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
tr.CompApp=Coilroom uygulaması (tek başına çalışır)
en.CompApp=Coilroom app (standalone)
tr.CompVst3=VST3 eklentisi (Cubase, Reaper, Studio One...)
en.CompVst3=VST3 plug-in (Cubase, Reaper, Studio One...)
tr.LaunchApp=Coilroom'u şimdi aç
en.LaunchApp=Open Coilroom now

[Types]
Name: "full"; Description: "{code:FullTypeName}"
Name: "custom"; Description: "{code:CustomTypeName}"; Flags: iscustom

[Components]
Name: "app";  Description: "{cm:CompApp}";  Types: full custom; Flags: fixed
Name: "vst3"; Description: "{cm:CompVst3}"; Types: full

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#BuildDir}\Standalone\Coilroom.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Components: app
Source: "..\CREDITS.md"; DestDir: "{app}"; Components: app
Source: "..\assets\ir\zachweeks\LICENSE.txt"; DestDir: "{app}\licenses"; DestName: "IR-ZachWeeks-CC-BY-SA-4.0.txt"; Components: app
Source: "..\assets\ir\darwinscat\LICENSE.txt"; DestDir: "{app}\licenses"; DestName: "IR-DarwinsCat-CC-BY-4.0.txt"; Components: app
Source: "{#BuildDir}\VST3\Coilroom.vst3\*"; DestDir: "{commoncf64}\VST3\Coilroom.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Coilroom"; Filename: "{app}\Coilroom.exe"
Name: "{group}\{cm:UninstallProgram,Coilroom}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Coilroom"; Filename: "{app}\Coilroom.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Coilroom.exe"; Description: "{cm:LaunchApp}"; Flags: nowait postinstall skipifsilent

[Code]
// Gelistirici makinesinde VST3 klasoru build'e giden bir symlink olabilir
// (scripts/link-vst3.ps1). Ustune kopyalamak build klasorune yazar, kaldirmak
// build'i silebilirdi: once SADECE link'i kaldir (hedefe dokunmaz), sonra gercek
// dosyalari kur. Kaldirirken Inno yalnizca kendi kurdugu dosyalari siler.
function GetFileAttributes(lpFileName: String): Cardinal;
  external 'GetFileAttributesW@kernel32.dll stdcall';

procedure CurStepChanged(CurStep: TSetupStep);
var
  Vst3Dir: String;
  Attributes: Cardinal;
begin
  if (CurStep = ssInstall) and WizardIsComponentSelected('vst3') then
  begin
    Vst3Dir := ExpandConstant('{commoncf64}\VST3\Coilroom.vst3');
    Attributes := GetFileAttributes(Vst3Dir);
    if (Attributes <> $FFFFFFFF) and ((Attributes and FILE_ATTRIBUTE_REPARSE_POINT) <> 0) then
    begin
      if RemoveDir(Vst3Dir) then
        Log('Removed VST3 symlink: ' + Vst3Dir)
      else
        Log('Could not remove VST3 symlink: ' + Vst3Dir);
    end;
  end;
end;

function FullTypeName(Param: String): String;
begin
  if ActiveLanguage = 'tr' then Result := 'Tam kurulum' else Result := 'Full installation';
end;

function CustomTypeName(Param: String): String;
begin
  if ActiveLanguage = 'tr' then Result := 'Özel kurulum' else Result := 'Custom installation';
end;
