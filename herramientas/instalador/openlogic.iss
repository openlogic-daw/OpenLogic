; Instalador de OpenLogic. Lo llama herramientas/empaquetar.py, que da:
;   Version (0.6.0), Etapa (alpha), Carpeta (la compilación), Salida y Sello
#ifndef Version
  #error Se compila con herramientas/empaquetar.py
#endif

[Setup]
AppId={{B3D0E3C6-5F0B-4C55-9E6B-0C1D2A4F7E61}
AppName=OpenLogic
AppVersion={#Version}
AppVerName=OpenLogic {#Version} {#Etapa}
AppPublisher=Edowave
AppPublisherURL=https://edowave.org/openlogic
AppSupportURL=https://github.com/openlogic-daw/OpenLogic/issues
AppUpdatesURL=https://github.com/openlogic-daw/OpenLogic/releases
VersionInfoVersion={#Version}
VersionInfoCompany=Edowave
VersionInfoCopyright=Developed by Edowave. Based on Ardour, (C) Paul Davis and others
VersionInfoProductName=OpenLogic
VersionInfoDescription=OpenLogic Setup
DefaultDirName={autopf}\OpenLogic
DefaultGroupName=OpenLogic
DisableProgramGroupPage=yes
PrivilegesRequired=admin
; con /CURRENTUSER se instala sin permisos en la carpeta del usuario
PrivilegesRequiredOverridesAllowed=commandline
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
AppMutex=OpenLogic9
ChangesAssociations=yes
LicenseFile={#Carpeta}\share\COPYING.GPL3
SetupIconFile=..\..\ardour\gtk2_ardour\icons\OpenLogic.ico
UninstallDisplayIcon={app}\bin\OpenLogic.exe
UninstallDisplayName=OpenLogic
WizardStyle=modern
WizardImageFile=franja-100.bmp,franja-150.bmp,franja-200.bmp
WizardSmallImageFile=icono-100.bmp,icono-150.bmp,icono-200.bmp
Compression=lzma2/max
SolidCompression=yes
LZMAUseSeparateProcess=yes
LZMANumBlockThreads=4
OutputDir={#Salida}
OutputBaseFilename=OpenLogic-Setup

[Languages]
Name: en; MessagesFile: "compiler:Default.isl"
Name: es; MessagesFile: "compiler:Languages\Spanish.isl"

[CustomMessages]
en.Updates=Updates:
es.Updates=Actualizaciones:
en.AutoUpdates=Check for new versions automatically (you can change it later in Settings)
es.AutoUpdates=Buscar versiones nuevas automáticamente (se puede cambiar después en Settings)
en.Files=Projects:
es.Files=Proyectos:
en.OpenProjects=Open .ardour projects with OpenLogic
es.OpenProjects=Abrir los proyectos .ardour con OpenLogic
en.Project=OpenLogic Project
es.Project=Proyecto de OpenLogic

[Tasks]
Name: desktopicon; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"
Name: projects; Description: "{cm:OpenProjects}"; GroupDescription: "{cm:Files}"
Name: updates; Description: "{cm:AutoUpdates}"; GroupDescription: "{cm:Updates}"

[Files]
Source: "{#Carpeta}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Salida}\files.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\OpenLogic"; Filename: "{app}\bin\OpenLogic.exe"; WorkingDir: "{app}\bin"
Name: "{autodesktop}\OpenLogic"; Filename: "{app}\bin\OpenLogic.exe"; WorkingDir: "{app}\bin"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\OpenLogic.Project"; ValueType: string; ValueData: "{cm:Project}"; Flags: uninsdeletekey; Tasks: projects
Root: HKA; Subkey: "Software\Classes\OpenLogic.Project\DefaultIcon"; ValueType: string; ValueData: "{app}\bin\OpenLogic.exe,0"; Tasks: projects
Root: HKA; Subkey: "Software\Classes\OpenLogic.Project\shell\open\command"; ValueType: string; ValueData: """{app}\bin\OpenLogic.exe"" ""%1"""; Tasks: projects
Root: HKA; Subkey: "Software\Classes\.ardour\OpenWithProgids"; ValueType: string; ValueName: "OpenLogic.Project"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: projects
Root: HKA; Subkey: "Software\Classes\.ardour"; ValueType: string; ValueData: "OpenLogic.Project"; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: projects

[Run]
Filename: "{app}\bin\OpenLogic.exe"; Description: "{cm:LaunchProgram,OpenLogic}"; WorkingDir: "{app}\bin"; Flags: nowait postinstall skipifsilent runasoriginaluser
Filename: "{app}\bin\OpenLogic.exe"; Parameters: "{code:Project}"; WorkingDir: "{app}\bin"; Flags: nowait runasoriginaluser; Check: IsUpdate

[UninstallDelete]
Type: files; Name: "{app}\install.ini"

[Code]
var
  Before: TStringList;

{ Restart and Update: OpenLogic la lanza justo al cerrarse }
function IsUpdate: Boolean;
begin
  Result := ExpandConstant('{param:UPDATE|0}') = '1';
end;

function Project(Param: String): String;
begin
  Result := ExpandConstant('{param:OPEN|}');
  if Result <> '' then
    Result := '"' + Result + '"';
end;

function InitializeSetup: Boolean;
var
  I: Integer;
begin
  if IsUpdate then
    for I := 1 to 300 do begin
      if not CheckForMutexes('OpenLogic9') then
        Break;
      Sleep(200);
    end;
  Result := True;
end;

{ install.ini: cómo llegó esta copia y si se eligió buscar versiones nuevas. En una
  actualización se queda como estaba: lo que manda entonces es Settings }
procedure WriteChoice;
var
  Lines: TArrayOfString;
  F, On: String;
begin
  F := ExpandConstant('{app}\install.ini');
  if IsUpdate and FileExists(F) then
    Exit;
  On := '0';
  if WizardIsTaskSelected('updates') then
    On := '1';
  SetArrayLength(Lines, 4);
  Lines[0] := 'Kind=setup';
  Lines[1] := 'Updates=' + On;
  Lines[2] := 'Stamp=' + GetDateTimeString('yyyymmddhhnnss', #0, #0);
  Lines[3] := 'Scope=all';
  if not IsAdminInstallMode then
    Lines[3] := 'Scope=user';
  SaveStringsToFile(F, Lines, False);
end;

{ Quita lo que traía la versión anterior y ya no trae esta }
procedure RemoveOld;
var
  Now: TStringList;
  I: Integer;
  F: String;
begin
  Now := TStringList.Create;
  try
    Now.LoadFromFile(ExpandConstant('{app}\files.txt'));
    Now.Sorted := True;
    for I := 0 to Before.Count - 1 do begin
      F := Before[I];
      if (F <> '') and (Now.IndexOf(F) < 0) and (Pos('..', F) = 0) and (Pos(':', F) = 0) and (F[1] <> '\') then
        DeleteFile(ExpandConstant('{app}\') + F);
    end;
  finally
    Now.Free;
  end;
end;

procedure CurStepChanged(Step: TSetupStep);
var
  F: String;
begin
  if Step = ssInstall then begin
    Before := TStringList.Create;
    F := ExpandConstant('{app}\files.txt');
    if FileExists(F) then
      Before.LoadFromFile(F);
  end else if Step = ssPostInstall then begin
    RemoveOld;
    WriteChoice;
  end;
end;
