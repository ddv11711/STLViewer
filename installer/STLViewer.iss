; CMake supplies BinDir, ViewerVersion and the setup output directory.
[Setup]
AppId={{C2A1D1B2-237D-4526-9C45-E7F85957FF8F}
AppName=STL Viewer
AppVersion={#ViewerVersion}
AppVerName=STL Viewer {#ViewerVersion}
VersionInfoVersion={#ViewerVersion}.0
VersionInfoDescription=Установка STL Viewer
VersionInfoProductName=STL Viewer
OutputBaseFilename=STLViewer-Setup-{#ViewerVersion}-x64
SetupIconFile=..\assets\viewer.ico
UninstallDisplayIcon={app}\STLViewer.exe
UninstallDisplayName=STL Viewer
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
UsePreviousPrivileges=no
DefaultDirName={autopf}\STL Viewer
ChangesAssociations=yes
DisableDirPage=no
DisableProgramGroupPage=yes
DisableWelcomePage=no
WizardStyle=modern dynamic windows11
Compression=lzma2
SolidCompression=yes

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Messages]
WelcomeLabel2=Мастер установит [name/ver].%n%nВыберите папку установки и укажите, где создать ярлыки программы.
WizardSelectTasks=Ярлыки программы
SelectTasksDesc=Где создать ярлыки STL Viewer?
SelectTasksLabel2=Отметьте нужные пункты и нажмите «Далее».

[Tasks]
Name: "desktopicon"; Description: "Создать ярлык на рабочем столе"; GroupDescription: "Ярлыки STL Viewer"; Flags: unchecked
Name: "startmenuicon"; Description: "Создать ярлык в меню «Пуск»"; GroupDescription: "Ярлыки STL Viewer"

[Files]
Source: "{#BinDir}\STLViewer.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BinDir}\STLThumbnail.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BinDir}\STLThumbnails.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autodesktop}\STL Viewer"; Filename: "{app}\STLViewer.exe"; WorkingDir: "{app}"; Tasks: desktopicon
Name: "{autoprograms}\STL Viewer"; Filename: "{app}\STLViewer.exe"; WorkingDir: "{app}"; Tasks: startmenuicon

[Run]
Filename: "{app}\STLViewer.exe"; Description: "Запустить STL Viewer"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{app}\STLThumbnails.exe"; Parameters: "{code:ScopeCommand|--setup-disable}"; Flags: runhidden waituntilterminated skipifdoesntexist; RunOnceId: "STLViewerThumbnails"

[Code]
var
  ThumbnailError: Boolean;

function ScopeCommand(Action: String): String;
begin
  Result := Action;
  if IsAdminInstallMode then
    Result := Action + '-all';
end;

// If a shortcut is deselected during an update, remove only links to this copy.
procedure RemoveOwnLink(const LinkPath: String);
var
  Shell, Link: Variant;
begin
  if not FileExists(LinkPath) then Exit;
  try
    Shell := CreateOleObject('WScript.Shell');
    Link := Shell.CreateShortcut(LinkPath);
    if (CompareText(Link.TargetPath, ExpandConstant('{app}\STLViewer.exe')) = 0)
      and (Link.Arguments = '') then
      DeleteFile(LinkPath);
  except
    Log(GetExceptionMessage);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Action, Notice: String;
  Code: Integer;
begin
  if CurStep <> ssPostInstall then Exit;

  if not WizardIsTaskSelected('desktopicon') then
    RemoveOwnLink(ExpandConstant('{autodesktop}\STL Viewer.lnk'));
  if not WizardIsTaskSelected('startmenuicon') then
    RemoveOwnLink(ExpandConstant('{autoprograms}\STL Viewer.lnk'));

  Action := ScopeCommand('--setup-enable');
  if not Exec(ExpandConstant('{app}\STLThumbnails.exe'), Action, ExpandConstant('{app}'),
              SW_HIDE, ewWaitUntilTerminated, Code) then
    Code := -1;
  Log(Format('STLThumbnails %s returned %d', [Action, Code]));
  if Code = 0 then Exit;

  ThumbnailError := True;
  if Code = 1 then
    Notice := 'Для одного или обоих форматов уже зарегистрирован другой обработчик эскизов. Его настройки сохранены.'
  else
    Notice := 'Не удалось зарегистрировать все эскизы STL и OBJ. Закройте окна Проводника и повторите установку.';
  SuppressibleMsgBox('Установка STL Viewer завершена не полностью. ' + Notice, mbError, MB_OK, IDOK);
end;

function GetCustomSetupExitCode: Integer;
begin
  if ThumbnailError then Result := 10 else Result := 0;
end;
