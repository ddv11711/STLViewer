; CMake supplies BinDir, ViewerVersion and the setup output directory.
#define ViewerAppId "{C2A1D1B2-237D-4526-9C45-E7F85957FF8F}"

[Setup]
AppId={{#ViewerAppId}
AppName=STL Viewer
AppVersion={#ViewerVersion}
AppVerName=STL Viewer {#ViewerVersion}
VersionInfoVersion={#ViewerVersion}.0
VersionInfoDescription=STL Viewer Setup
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
LanguageDetectionMethod=uilanguage
UsePreviousLanguage=no
ShowLanguageDialog=no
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
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Messages]
english.WelcomeLabel2=Setup will install [name/ver].%n%nChoose the installation folder and where to create shortcuts.
russian.WelcomeLabel2=Мастер установит [name/ver].%n%nВыберите папку установки и укажите, где создать ярлыки программы.
english.WizardSelectTasks=Shortcuts
russian.WizardSelectTasks=Ярлыки программы
english.SelectTasksDesc=Where would you like to create STL Viewer shortcuts?
russian.SelectTasksDesc=Где создать ярлыки STL Viewer?
english.SelectTasksLabel2=Select the shortcuts you want, then click Next.
russian.SelectTasksLabel2=Отметьте нужные пункты и нажмите «Далее».

[CustomMessages]
english.Shortcuts=STL Viewer shortcuts
russian.Shortcuts=Ярлыки STL Viewer
english.DesktopLink=Create a desktop shortcut
russian.DesktopLink=Создать ярлык на рабочем столе
english.StartLink=Create a Start menu shortcut
russian.StartLink=Создать ярлык в меню «Пуск»
english.OpenViewer=Launch STL Viewer
russian.OpenViewer=Запустить STL Viewer
english.UpdateTitle=Update STL Viewer
russian.UpdateTitle=Обновление STL Viewer
english.UpdateInfo=Setup will update STL Viewer in its current folder.
russian.UpdateInfo=Мастер обновит программу в прежней папке.
english.CloseWindows=Setup will close any open STL Viewer windows before updating.
russian.CloseWindows=Перед обновлением мастер закроет открытые окна STL Viewer.
english.UpdateButton=&Update
russian.UpdateButton=&Обновить
english.CurrentVersion=Installed version
russian.CurrentVersion=Установленная версия
english.TargetVersion=Version to install
russian.TargetVersion=Версия для установки
english.InstallFolder=Installation folder
russian.InstallFolder=Папка установки
english.KeepSettings=Setup will keep your shortcut preferences, theme, language, and recent files.
russian.KeepSettings=Параметры ярлыков, тема, язык и история открытых файлов сохранятся.
english.UpdatingViewer=Please wait while Setup updates STL Viewer.
russian.UpdatingViewer=Подождите, пока мастер обновит программу.
english.UpdateComplete=STL Viewer has been updated
russian.UpdateComplete=STL Viewer обновлён
english.VersionInstalled=Version {#ViewerVersion} is now installed.
russian.VersionInstalled=Установлена версия {#ViewerVersion}.
english.CannotClose=Setup could not close STL Viewer. Close the application and retry the update.
russian.CannotClose=Не удалось закрыть STL Viewer. Закройте программу и повторите обновление.
english.ThumbnailConflict=Another thumbnail provider is already registered for one or both formats. Its settings were preserved.
russian.ThumbnailConflict=Для одного или обоих форматов уже зарегистрирован другой обработчик эскизов. Его настройки сохранены.
english.ThumbnailFailure=Setup could not enable all STL and OBJ thumbnails. Close File Explorer windows and run Setup again.
russian.ThumbnailFailure=Не удалось зарегистрировать все эскизы STL и OBJ. Закройте окна Проводника и повторите установку.
english.Incomplete=STL Viewer installation is incomplete.
russian.Incomplete=Установка STL Viewer завершена не полностью.

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopLink}"; GroupDescription: "{cm:Shortcuts}"; Flags: unchecked
Name: "startmenuicon"; Description: "{cm:StartLink}"; GroupDescription: "{cm:Shortcuts}"

[Files]
Source: "{#BinDir}\STLViewer.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BinDir}\STLThumbnail.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BinDir}\STLThumbnails.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autodesktop}\STL Viewer"; Filename: "{app}\STLViewer.exe"; WorkingDir: "{app}"; Tasks: desktopicon
Name: "{autoprograms}\STL Viewer"; Filename: "{app}\STLViewer.exe"; WorkingDir: "{app}"; Tasks: startmenuicon

[Run]
Filename: "{app}\STLViewer.exe"; Description: "{cm:OpenViewer}"; Flags: nowait postinstall skipifsilent; Check: IsFirstInstall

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
    WizardForm.PageNameLabel.Caption := CustomMessage('UpdateTitle');
    WizardForm.PageDescriptionLabel.Caption := CustomMessage('UpdateInfo');
    WizardForm.ReadyLabel.Caption := CustomMessage('CloseWindows');
    WizardForm.NextButton.Caption := CustomMessage('UpdateButton');
    with WizardForm.ReadyMemo.Lines do begin
      Clear;
      if InstalledVersion <> '' then Add(CustomMessage('CurrentVersion') + '    ' + InstalledVersion);
      Add(CustomMessage('TargetVersion') + '    {#ViewerVersion}');
      Add('');
      Add(CustomMessage('InstallFolder'));
      Add('    ' + WizardDirValue);
      Add('');
      Add(CustomMessage('KeepSettings'));
    end;
  end else if CurPageID = wpInstalling then begin
    WizardForm.PageNameLabel.Caption := CustomMessage('UpdateTitle');
    WizardForm.PageDescriptionLabel.Caption := CustomMessage('UpdatingViewer');
  end else if (CurPageID = wpFinished) and not ThumbnailError then begin
    WizardForm.FinishedHeadingLabel.Caption := CustomMessage('UpdateComplete');
    WizardForm.FinishedLabel.Caption := CustomMessage('VersionInstalled');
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
        Result := CustomMessage('CannotClose');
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
    Notice := CustomMessage('ThumbnailConflict')
  else
    Notice := CustomMessage('ThumbnailFailure');
  SuppressibleMsgBox(CustomMessage('Incomplete') + ' ' + Notice, mbError, MB_OK, IDOK);
end;

function GetCustomSetupExitCode: Integer;
begin
  if ThumbnailError then Result := 10 else Result := 0;
end;
