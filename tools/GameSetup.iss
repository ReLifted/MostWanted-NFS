[Setup]
AppId=ReLifted.{#GameId}
AppName={#GameName}
AppVersion={#GameVersion}
AppPublisher=ReLifted
VersionInfoVersion={#GameVersion}
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
DefaultDirName={localappdata}\ReLifted\Games\{#GameName}
DefaultGroupName=ReLifted
DisableProgramGroupPage=yes
AllowNoIcons=yes
DisableDirPage=no
UninstallFilesDir={app}\data\uninstall
UninstallDisplayIcon={app}\{#GameName}.exe
SetupIconFile={#Icon}
OutputDir={#Output}
OutputBaseFilename={#PackageName}-Setup
WizardStyle=modern
Compression=lzma2/fast
SolidCompression=yes
CloseApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "{#LauncherSetup}"; DestDir: "{tmp}"; DestName: "ReLiftedLauncherSetup.exe"; Flags: deleteafterinstall
Source: "{#Stage}\{#GameName}.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Stage}\data\*"; DestDir: "{app}\data"; Excludes: "*.ini,*.toml"; Flags: ignoreversion recursesubdirs
Source: "{#Stage}\data\*.ini"; DestDir: "{app}\data"; Flags: skipifsourcedoesntexist onlyifdoesntexist uninsneveruninstall
Source: "{#Stage}\data\*.toml"; DestDir: "{app}\data"; Flags: skipifsourcedoesntexist onlyifdoesntexist uninsneveruninstall
Source: "{#Stage}\relifted.game.json"; DestDir: "{app}"; Flags: ignoreversion; AfterInstall: RegisterGame

[Icons]
Name: "{group}\{#GameName}"; Filename: "{localappdata}\ReLifted\Launcher\ReLiftedLauncher.exe"; Parameters: "--manifest ""{app}\relifted.game.json"""; WorkingDir: "{app}"; IconFilename: "{app}\{#GameName}.exe"
Name: "{userdesktop}\{#GameName}"; Filename: "{localappdata}\ReLifted\Launcher\ReLiftedLauncher.exe"; Parameters: "--manifest ""{app}\relifted.game.json"""; WorkingDir: "{app}"; IconFilename: "{app}\{#GameName}.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\{#GameName}.exe"; Description: "{cm:LaunchProgram,{#GameName}}"; Flags: nowait postinstall skipifsilent

[CustomMessages]
english.SetupError=ReLifted Launcher setup failed. Repair the launcher and retry.
spanish.SetupError=Error al instalar ReLifted Launcher. Repare el programa e inténtelo de nuevo.
english.MixedFolder=Choose a separate folder for this installation.
spanish.MixedFolder=Seleccione una carpeta separada para esta instalación.

[Code]
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Folder: String;
begin
  Folder := ExpandConstant('{app}\');
  Result := '';
  if FileExists(Folder + 'data\relifted.portable') or FileExists(Folder + 'data\ReLiftedLauncher.exe')
     or FileExists(Folder + 'Uninstall.exe')
     or (FileExists(Folder + 'relifted.game.json') and not FileExists(Folder + '{#GameName}.exe')) then
    Result := CustomMessage('MixedFolder');
end;

procedure RegisterGame;
var
  ResultCode: Integer;
begin
  if not Exec(ExpandConstant('{tmp}\ReLiftedLauncherSetup.exe'),
      ExpandConstant('--install-game "{app}\relifted.game.json"'), '', SW_HIDE, ewWaitUntilTerminated, ResultCode)
      or (ResultCode <> 0) then
    RaiseException(CustomMessage('SetupError'));
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  ResultCode: Integer;
begin
  if Step = usUninstall then
    Exec(ExpandConstant('{localappdata}\ReLifted\Launcher\ReLiftedLauncher.exe'),
         ExpandConstant('--unregister-game "{app}\relifted.game.json"'), '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
end;
