; CMake supplies BinDir, ViewerVersion and the setup output directory.
#define ViewerAppId "{C2A1D1B2-237D-4526-9C45-E7F85957FF8F}"

[Setup]
AppId={{#ViewerAppId}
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
UsePreviousPrivileges=yes
UsePreviousAppDir=yes
UsePreviousTasks=yes
CloseApplications=yes
CloseApplicationsFilter=STLViewer.exe
RestartApplications=no
DefaultDirName={autopf}\STL Viewer
ChangesAssociations=yes
DisableDirPage=no
AlwaysShowDirOnReadyPage=yes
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
Filename: "{app}\STLViewer.exe"; Description: "Запустить STL Viewer"; Flags: nowait postinstall skipifsilent; Check: IsFirstInstall

[UninstallRun]
Filename: "{app}\STLThumbnails.exe"; Parameters: "{code:ScopeCommand|--setup-disable}"; Flags: runhidden waituntilterminated skipifdoesntexist; RunOnceId: "STLViewerThumbnails"

[Code]
const
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#ViewerAppId}_is1';
  WM_CLOSE = $0010;
  ProcessQueryLimitedInformation = $1000;
  SynchronizeAccess = $100000;
  CloseTimeoutMs = 5000;

var
  ThumbnailError: Boolean;
  Updating: Boolean;
  InstalledVersion: String;

function FindWindowEx(Parent, After: HWND; ClassName: String; Title: LongWord): HWND;
  external 'FindWindowExW@user32.dll stdcall setuponly';
function GetWindowThreadProcessId(Wnd: HWND; var ProcessId: LongWord): LongWord;
  external 'GetWindowThreadProcessId@user32.dll stdcall setuponly';
function OpenProcess(Access: LongWord; Inherit: Boolean; ProcessId: LongWord): THandle;
  external 'OpenProcess@kernel32.dll stdcall setuponly';
function QueryFullProcessImageName(Process: THandle; Flags: LongWord;
  Buffer: String; var Count: LongWord): Boolean;
  external 'QueryFullProcessImageNameW@kernel32.dll stdcall setuponly';
function WaitForSingleObject(Handle: THandle; Timeout: LongWord): LongWord;
  external 'WaitForSingleObject@kernel32.dll stdcall setuponly';
function CloseHandle(Handle: THandle): Boolean;
  external 'CloseHandle@kernel32.dll stdcall setuponly';

procedure InitializeWizard;
var
  PreviousDir: String;
begin
  // HKA follows the installation scope selected by Inno Setup.
  if not RegQueryStringValue(HKA, UninstallKey, 'Inno Setup: App Path', PreviousDir) then Exit;
  Updating := (PreviousDir <> '') and
    (CompareText(AddBackslash(PreviousDir), AddBackslash(WizardDirValue)) = 0) and
    FileExists(AddBackslash(PreviousDir) + 'STLViewer.exe');
  if Updating then begin
    RegQueryStringValue(HKA, UninstallKey, 'DisplayVersion', InstalledVersion);
    Log('Updating STL Viewer ' + InstalledVersion + ' in ' + PreviousDir);
  end;
end;

function IsFirstInstall: Boolean;
begin
  Result := not Updating;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := Updating and (PageID in [wpWelcome, wpSelectDir, wpSelectTasks]);
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if not Updating then Exit;
  if CurPageID = wpReady then begin
    WizardForm.PageNameLabel.Caption := 'Обновление STL Viewer';
    WizardForm.PageDescriptionLabel.Caption := 'Мастер обновит программу в прежней папке.';
    WizardForm.ReadyLabel.Caption := 'Перед обновлением мастер закроет открытые окна STL Viewer.';
    WizardForm.NextButton.Caption := '&Обновить';
    with WizardForm.ReadyMemo.Lines do begin
      Clear;
      if InstalledVersion <> '' then Add('Установленная версия    ' + InstalledVersion);
      Add('Версия для установки    {#ViewerVersion}');
      Add('');
      Add('Папка установки');
      Add('    ' + WizardDirValue);
      Add('');
      Add('Параметры ярлыков, тема и история открытых файлов сохранятся.');
    end;
  end else if CurPageID = wpInstalling then begin
    WizardForm.PageNameLabel.Caption := 'Обновление STL Viewer';
    WizardForm.PageDescriptionLabel.Caption := 'Подождите, пока мастер обновит программу.';
  end else if (CurPageID = wpFinished) and not ThumbnailError then begin
    WizardForm.FinishedHeadingLabel.Caption := 'STL Viewer обновлён';
    WizardForm.FinishedLabel.Caption := 'Установлена версия {#ViewerVersion}.';
  end;
end;

// Other builds use the same window class. Only close a window whose executable
// is about to be replaced, and wait for the process to release its files.
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Wnd: HWND;
  Process: THandle;
  ProcessId, Count: LongWord;
  Target, Image: String;
begin
  Result := '';
  if not Updating then Exit;
  Target := ExpandConstant('{app}\STLViewer.exe');
  Wnd := 0;
  while True do begin
    Wnd := FindWindowEx(0, Wnd, 'STLViewer.MainWindow', 0);
    if Wnd = 0 then Exit;
    if GetWindowThreadProcessId(Wnd, ProcessId) = 0 then Continue;
    Process := OpenProcess(ProcessQueryLimitedInformation or SynchronizeAccess, False, ProcessId);
    if Process = 0 then Continue;
    try
      Count := 32768;
      SetLength(Image, Count);
      if not QueryFullProcessImageName(Process, 0, Image, Count) then Continue;
      SetLength(Image, Count);
      if CompareText(Image, Target) <> 0 then Continue;
      Log(Format('Closing STL Viewer PID %d (%s)', [ProcessId, Image]));
      PostMessage(Wnd, WM_CLOSE, 0, 0);
      if WaitForSingleObject(Process, CloseTimeoutMs) <> 0 then begin
        Result := 'Не удалось закрыть STL Viewer. Закройте программу и повторите обновление.';
        Exit;
      end;
      // The window handle is no longer valid. Look for another instance.
      Wnd := 0;
    finally
      CloseHandle(Process);
    end;
  end;
end;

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
