;-----------------------------------------------------------------------------;
; TrapShack RGB installer (Inno Setup 6)                                      ;
;                                                                             ;
;   One click: installs the app, the PawnIO driver for motherboard / RAM      ;
;   lighting, and the background service that restores your lighting at       ;
;   startup and after sleep.                                                  ;
;                                                                             ;
;   Also:                                                                     ;
;     - spots other RGB apps that are running and offers to close them        ;
;     - can stop L-Connect 3 starting with Windows (it locks the Lian Li      ;
;       wireless receiver). Everything it changes is recorded and put back    ;
;       when TrapShack RGB is uninstalled.                                    ;
;     - upgrades cleanly: stops the service and closes the app first          ;
;     - uninstalls cleanly: removes the service and sign-in shortcut, and     ;
;       asks before deleting your settings and saved profiles                 ;
;-----------------------------------------------------------------------------;

#define AppName      "TrapShack RGB"
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#define AppExe       "TrapShack RGB.exe"
#ifndef AppSource
  #define AppSource  "..\dist\TrapShack RGB"
#endif
#define ServiceName  "TrapShackRGB"
#define RestoreKey   "Software\TrapShack RGB\Restore"

#ifexist "redist\PawnIO_setup.exe"
  #define HavePawnIO
#endif

[Setup]
AppId={{7B2C6E0A-5D7B-4E62-9F0B-2A61C1A9E3D4}
AppName={#AppName}
AppVersion={#AppVersion}
; The version on the installer file itself, so the release script can check it
VersionInfoVersion={#AppVersion}
VersionInfoProductTextVersion={#AppVersion}
AppVerName={#AppName}
AppPublisher=TrapShack
DefaultDirName={autopf}\TrapShack RGB
DefaultGroupName=TrapShack RGB
DisableProgramGroupPage=yes
DisableDirPage=auto
DisableReadyPage=yes
OutputDir=..\dist
OutputBaseFilename=TrapShack-RGB-Setup
SetupIconFile=..\qt\TrapShackRGB.ico
UninstallDisplayIcon={app}\TrapShackRGB-logo5.ico
; Tell Windows to refresh its icons, so the new logo replaces the old one
ChangesAssociations=yes
UninstallDisplayName={#AppName}
WizardStyle=modern
WizardImageFile=wizard.bmp,wizard-200.bmp
WizardSmallImageFile=wizard-small.bmp,wizard-small-200.bmp
Compression=lzma2/ultra64
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
CloseApplications=yes
RestartApplications=no
MinVersion=10.0

[Messages]
WelcomeLabel1=Welcome to TrapShack RGB
WelcomeLabel2=One app for all your RGB.%n%nThis installs TrapShack RGB, the driver it needs for motherboard and RAM lighting, and a tiny background service that brings your lighting back every time your PC starts.
FinishedHeadingLabel=TrapShack RGB is ready
FinishedLabelNoIcons=Pick a color, pick an effect, done. Your lighting will come back by itself every time you start your PC.
FinishedLabel=Pick a color, pick an effect, done. Your lighting will come back by itself every time you start your PC.

[Tasks]
Name: "service"; Description: "Restore my lighting when the PC starts and after sleep (recommended)"
#ifdef HavePawnIO
Name: "pawnio";  Description: "Install the PawnIO driver for motherboard and RAM lighting (recommended)"
#endif
Name: "lconnect"; Description: "Stop L-Connect 3 starting with Windows (it locks the Lian Li wireless receiver; put back if you uninstall)"; Check: LConnectInstalled
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked

[InstallDelete]
; The logos before this one
Type: files; Name: "{app}\TrapShackRGB-logo2.ico"
Type: files; Name: "{app}\TrapShackRGB-logo3.ico"
Type: files; Name: "{app}\TrapShackRGB-logo4.ico"

[Files]
Source: "{#AppSource}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
; The logo under a new name: Windows caches icons by file, so a new
; name makes the Start menu and desktop shortcuts pick up the new logo
Source: "..\qt\TrapShackRGB.ico"; DestDir: "{app}"; DestName: "TrapShackRGB-logo5.ico"; Flags: ignoreversion
#ifdef HavePawnIO
Source: "redist\PawnIO_setup.exe"; DestDir: "{app}\drivers"; Flags: ignoreversion
#endif

[Icons]
Name: "{autoprograms}\TrapShack RGB"; Filename: "{app}\{#AppExe}"; IconFilename: "{app}\TrapShackRGB-logo5.ico"
Name: "{autodesktop}\TrapShack RGB";  Filename: "{app}\{#AppExe}"; IconFilename: "{app}\TrapShackRGB-logo5.ico"; Tasks: desktopicon

[Run]
#ifdef HavePawnIO
Filename: "{app}\drivers\PawnIO_setup.exe"; Parameters: "-install -silent"; StatusMsg: "Installing the PawnIO driver..."; Tasks: pawnio; Flags: waituntilterminated
#endif
Filename: "{app}\{#AppExe}"; Parameters: "--service-install"; StatusMsg: "Setting up the background lighting service..."; Tasks: service; Flags: runhidden waituntilterminated
; Clear the icon cache so the taskbar, Start menu and pinned shortcuts show the new logo
Filename: "{sys}\ie4uinit.exe"; Parameters: "-show"; Flags: runhidden skipifdoesntexist runasoriginaluser
Filename: "{app}\{#AppExe}"; Description: "Open TrapShack RGB"; Flags: nowait postinstall skipifsilent runasoriginaluser
; After an automatic update (silent), open the new version straight away
Filename: "{app}\{#AppExe}"; Flags: nowait runasoriginaluser; Check: WizardSilent

[UninstallRun]
Filename: "{app}\{#AppExe}"; Parameters: "--service-uninstall"; Flags: runhidden waituntilterminated; RunOnceId: "RemoveTrapShackService"

[UninstallDelete]
Type: filesandordirs; Name: "{app}\service_config"
Type: files;          Name: "{userstartup}\TrapShack RGB.lnk"
Type: filesandordirs; Name: "{commonappdata}\TrapShack RGB"
; The service runs as Windows itself, and starts there before it goes to its own folder
Type: filesandordirs; Name: "{sys}\config\systemprofile\AppData\Roaming\TrapShack RGB"

[Code]
{-----------------------------------------------------------------------------}
{ Other RGB apps that fight for the same devices                              }
{-----------------------------------------------------------------------------}
const
  ConflictCount = 8;

var
  ConflictExe:      array[0..7] of String;
  ConflictName:     array[0..7] of String;
  RunningConflicts: TArrayOfString;
  ConflictPage:     TInputOptionWizardPage;

procedure InitConflicts;
begin
  ConflictExe[0] := 'L-Connect 3.exe';   ConflictName[0] := 'L-Connect 3 (Lian Li)';
  ConflictExe[1] := 'iCUE.exe';          ConflictName[1] := 'Corsair iCUE';
  ConflictExe[2] := 'SignalRgb.exe';     ConflictName[2] := 'SignalRGB';
  ConflictExe[3] := 'OpenRGB.exe';       ConflictName[3] := 'Another RGB app';
  ConflictExe[4] := 'NZXT CAM.exe';      ConflictName[4] := 'NZXT CAM';
  ConflictExe[5] := 'TT RGB Plus.exe';   ConflictName[5] := 'Thermaltake TT RGB Plus';
  ConflictExe[6] := 'RGBFusion.exe';     ConflictName[6] := 'Gigabyte RGB Fusion';
  ConflictExe[7] := 'Razer Synapse 3.exe'; ConflictName[7] := 'Razer Synapse';
end;

{ Ask Windows (WMI) whether a process with this file name is running }
function IsProcessRunning(const ExeName: String): Boolean;
var
  Locator, Service, Items: Variant;
begin
  Result := False;
  try
    Locator := CreateOleObject('WbemScripting.SWbemLocator');
    Service := Locator.ConnectServer('.', 'root\CIMV2');
    Items   := Service.ExecQuery('SELECT ProcessId FROM Win32_Process WHERE Name = ''' + ExeName + '''');
    Result  := Items.Count > 0;
  except
    Result := False;
  end;
end;

procedure KillProcess(const ExeName: String);
var
  ResultCode: Integer;
begin
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM "' + ExeName + '"', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
end;

{-----------------------------------------------------------------------------}
{ L-Connect 3                                                                 }
{-----------------------------------------------------------------------------}
function LConnectInstalled: Boolean;
begin
  Result := DirExists(ExpandConstant('{commonpf64}\L-Connect 3'))
         or DirExists(ExpandConstant('{commonpf32}\L-Connect 3'))
         or IsProcessRunning('L-Connect 3.exe');
end;

function IsLConnect(const Text: String): Boolean;
begin
  Result := Pos('l-connect', Lowercase(Text)) > 0;
end;

function RestoreDir: String;
begin
  Result := ExpandConstant('{commonappdata}\TrapShack RGB\Restore');
end;

{ Run keys: remove L-Connect entries, remembering them }
procedure DisableRunKey(RootKey: Integer; const RootName, SubKey: String);
var
  Names: TArrayOfString;
  Data:  String;
  I:     Integer;
begin
  if not RegGetValueNames(RootKey, SubKey, Names) then
    exit;

  for I := 0 to GetArrayLength(Names) - 1 do
  begin
    if RegQueryStringValue(RootKey, SubKey, Names[I], Data) and (IsLConnect(Data) or IsLConnect(Names[I])) then
    begin
      RegWriteStringValue(HKLM64, '{#RestoreKey}', 'Run|' + RootName + '|' + Names[I], Data);
      RegDeleteValue(RootKey, SubKey, Names[I]);
      Log('Disabled startup entry ' + RootName + '\' + Names[I]);
    end;
  end;
end;

{ Startup folder shortcuts: move aside, remembering where they were }
procedure DisableStartupFolder(const Folder, Tag: String);
var
  Find:   TFindRec;
  Backup: String;
begin
  if not FindFirst(AddBackslash(Folder) + '*L-Connect*', Find) then
    exit;

  try
    repeat
      ForceDirectories(RestoreDir);
      Backup := AddBackslash(RestoreDir) + Tag + '_' + Find.Name;
      if FileCopy(AddBackslash(Folder) + Find.Name, Backup, False) then
      begin
        DeleteFile(AddBackslash(Folder) + Find.Name);
        RegWriteStringValue(HKLM64, '{#RestoreKey}', 'Link|' + Backup, AddBackslash(Folder) + Find.Name);
        Log('Moved startup shortcut ' + Find.Name);
      end;
    until not FindNext(Find);
  finally
    FindClose(Find);
  end;
end;

{ Services that start automatically: switch to manual, remembering the old setting }
procedure DisableServices;
var
  Names:     TArrayOfString;
  ImagePath: String;
  StartType: Cardinal;
  I:         Integer;
  Key:       String;
begin
  if not RegGetSubkeyNames(HKLM64, 'SYSTEM\CurrentControlSet\Services', Names) then
    exit;

  for I := 0 to GetArrayLength(Names) - 1 do
  begin
    Key := 'SYSTEM\CurrentControlSet\Services\' + Names[I];
    if RegQueryStringValue(HKLM64, Key, 'ImagePath', ImagePath) and IsLConnect(ImagePath)
       and RegQueryDWordValue(HKLM64, Key, 'Start', StartType) and (StartType = 2) then
    begin
      RegWriteStringValue(HKLM64, '{#RestoreKey}', 'Service|' + Names[I], IntToStr(StartType));
      RegWriteDWordValue(HKLM64, Key, 'Start', 3);
      Log('Set service ' + Names[I] + ' to manual start');
    end;
  end;
end;

{ Scheduled tasks named after L-Connect: disable, remembering them }
procedure DisableTasks;
var
  ListFile:   String;
  Lines:      TArrayOfString;
  I, Q:       Integer;
  Line, Name: String;
  ResultCode: Integer;
begin
  ListFile := ExpandConstant('{tmp}\tasks.csv');
  if not Exec(ExpandConstant('{cmd}'), '/C ""' + ExpandConstant('{sys}\schtasks.exe') + '" /query /fo csv /nh > "' + ListFile + '""',
              '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    exit;

  if not LoadStringsFromFile(ListFile, Lines) then
    exit;

  for I := 0 to GetArrayLength(Lines) - 1 do
  begin
    Line := Lines[I];
    if (Length(Line) > 2) and (Line[1] = '"') then
    begin
      Line := Copy(Line, 2, Length(Line));
      Q    := Pos('"', Line);
      if Q > 0 then
      begin
        Name := Copy(Line, 1, Q - 1);
        if IsLConnect(Name) and (RegQueryStringValue(HKLM64, '{#RestoreKey}', 'Task|' + Name, Line) = False) then
        begin
          if Exec(ExpandConstant('{sys}\schtasks.exe'), '/change /tn "' + Name + '" /disable', '', SW_HIDE, ewWaitUntilTerminated, ResultCode)
             and (ResultCode = 0) then
          begin
            RegWriteStringValue(HKLM64, '{#RestoreKey}', 'Task|' + Name, '1');
            Log('Disabled scheduled task ' + Name);
          end;
        end;
      end;
    end;
  end;
end;

procedure DisableLConnectStartup;
begin
  DisableRunKey(HKCU,   'HKCU',   'Software\Microsoft\Windows\CurrentVersion\Run');
  DisableRunKey(HKLM64, 'HKLM64', 'Software\Microsoft\Windows\CurrentVersion\Run');
  DisableRunKey(HKLM32, 'HKLM32', 'Software\Microsoft\Windows\CurrentVersion\Run');
  DisableStartupFolder(ExpandConstant('{userstartup}'),   'user');
  DisableStartupFolder(ExpandConstant('{commonstartup}'), 'common');
  DisableServices;
  DisableTasks;
end;

{ Put back everything DisableLConnectStartup changed }
procedure RestoreLConnectStartup;
var
  Names:      TArrayOfString;
  I, P:       Integer;
  Kind, Rest: String;
  Value:      String;
  RootName:   String;
  RootKey:    Integer;
  ResultCode: Integer;
begin
  if not RegGetValueNames(HKLM64, '{#RestoreKey}', Names) then
    exit;

  for I := 0 to GetArrayLength(Names) - 1 do
  begin
    if not RegQueryStringValue(HKLM64, '{#RestoreKey}', Names[I], Value) then
      continue;

    P := Pos('|', Names[I]);
    if P = 0 then
      continue;

    Kind := Copy(Names[I], 1, P - 1);
    Rest := Copy(Names[I], P + 1, Length(Names[I]));

    if Kind = 'Run' then
    begin
      P        := Pos('|', Rest);
      RootName := Copy(Rest, 1, P - 1);
      Rest     := Copy(Rest, P + 1, Length(Rest));
      if RootName = 'HKCU' then RootKey := HKCU
      else if RootName = 'HKLM32' then RootKey := HKLM32
      else RootKey := HKLM64;
      RegWriteStringValue(RootKey, 'Software\Microsoft\Windows\CurrentVersion\Run', Rest, Value);
    end
    else if Kind = 'Link' then
    begin
      if FileExists(Rest) then
        FileCopy(Rest, Value, False);
    end
    else if Kind = 'Service' then
    begin
      RegWriteDWordValue(HKLM64, 'SYSTEM\CurrentControlSet\Services\' + Rest, 'Start', StrToIntDef(Value, 2));
    end
    else if Kind = 'Task' then
    begin
      Exec(ExpandConstant('{sys}\schtasks.exe'), '/change /tn "' + Rest + '" /enable', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
    end;
  end;

  RegDeleteKeyIncludingSubkeys(HKLM64, '{#RestoreKey}');
  RegDeleteKeyIfEmpty(HKLM64, 'Software\TrapShack RGB');
end;

{-----------------------------------------------------------------------------}
{ Our own service and app                                                     }
{-----------------------------------------------------------------------------}
function ServiceRunning: Boolean;
var
  ResultCode: Integer;
  OutFile:    String;
  Lines:      TArrayOfString;
  I:          Integer;
begin
  Result  := False;
  OutFile := ExpandConstant('{tmp}\svc.txt');
  if Exec(ExpandConstant('{cmd}'), '/C ""' + ExpandConstant('{sys}\sc.exe') + '" query {#ServiceName} > "' + OutFile + '""',
          '', SW_HIDE, ewWaitUntilTerminated, ResultCode) and LoadStringsFromFile(OutFile, Lines) then
  begin
    for I := 0 to GetArrayLength(Lines) - 1 do
      if (Pos('STATE', Lines[I]) > 0) and (Pos('STOPPED', Lines[I]) = 0) then
        Result := True;
  end;
end;

{ Stop the service and wait until it has really stopped (up to 20 s) so it
  never holds the exe or the hardware while files are replaced }
procedure StopOurService;
var
  ResultCode: Integer;
  Waited:     Integer;
begin
  if not Exec(ExpandConstant('{sys}\sc.exe'), 'stop {#ServiceName}', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    exit;

  Waited := 0;
  while ServiceRunning and (Waited < 20000) do
  begin
    Sleep(500);
    Waited := Waited + 500;
  end;
end;

{-----------------------------------------------------------------------------}
{ Wizard                                                                      }
{-----------------------------------------------------------------------------}
procedure InitializeWizard;
var
  I, Count: Integer;
  List:     String;
begin
  InitConflicts;

  Count := 0;
  List  := '';
  SetArrayLength(RunningConflicts, 0);

  for I := 0 to ConflictCount - 1 do
  begin
    if IsProcessRunning(ConflictExe[I]) then
    begin
      SetArrayLength(RunningConflicts, Count + 1);
      RunningConflicts[Count] := ConflictExe[I];
      Count := Count + 1;
      List  := List + '   ' + #8226 + '  ' + ConflictName[I] + #13#10;
    end;
  end;

  ConflictPage := CreateInputOptionPage(wpSelectTasks,
    'Other RGB apps are running',
    'They can fight TrapShack RGB for control of your lighting.',
    'These are running right now:' + #13#10 + #13#10 + List + #13#10 +
    'TrapShack RGB works best as the only RGB app. Anything unsaved in them will be lost if they are closed.',
    False, False);
  ConflictPage.Add('Close them for me now');
  ConflictPage.Values[0] := True;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = ConflictPage.ID) and (GetArrayLength(RunningConflicts) = 0);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  I: Integer;
begin
  Result := '';

  { Close other RGB apps if asked }
  if (GetArrayLength(RunningConflicts) > 0) and ConflictPage.Values[0] and not WizardSilent then
    for I := 0 to GetArrayLength(RunningConflicts) - 1 do
      KillProcess(RunningConflicts[I]);

  { Upgrades: stop our service and close our app (it may be hiding in the tray) }
  StopOurService;
  KillProcess('{#AppExe}');
end;

{ Windows Security sometimes mistakes a small, unsigned app for a virus and
  removes it. Saying so beats an app that silently disappears }
procedure WarnIfRemoved;
begin
  if not FileExists(ExpandConstant('{app}\{#AppExe}')) then
    SuppressibleMsgBox('Windows Security removed TrapShack RGB while it was being installed.' + #13#10 + #13#10 +
                       'It mistook the app for a virus. Please tell whoever sent you TrapShack RGB, ' +
                       'and install the next version when it comes out.',
                       mbError, MB_OK, IDOK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssDone then
    WarnIfRemoved;

  if (CurStep = ssPostInstall) and WizardIsTaskSelected('lconnect') then
    DisableLConnectStartup;
end;

{-----------------------------------------------------------------------------}
{ Uninstall                                                                   }
{-----------------------------------------------------------------------------}
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  UserData: String;
begin
  if CurUninstallStep = usUninstall then
  begin
    KillProcess('{#AppExe}');
    RestoreLConnectStartup;
  end;

  if CurUninstallStep = usPostUninstall then
  begin
    UserData := ExpandConstant('{userappdata}\TrapShack RGB');

    if DirExists(UserData) and not UninstallSilent then
    begin
      if MsgBox('Also delete your TrapShack RGB settings and saved profiles?' + #13#10 + #13#10 +
                'Choose No to keep them for next time you install.',
                mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
        DelTree(UserData, True, True, True);
    end;
  end;
end;
