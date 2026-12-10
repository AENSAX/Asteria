; The application ID must stay unchanged across releases.
#ifndef ProjectRoot
  #define ProjectRoot AddBackslash(SourcePath) + "..\.."
#endif
#ifndef AppVersion
  #error AppVersion is required
#endif
#ifndef PayloadDir
  #error PayloadDir is required
#endif
#ifndef OutputDir
  #define OutputDir ProjectRoot + "\dist"
#endif

[Setup]
AppId={{91F837B3-5040-4D9A-AB9D-B68CF4B0674C}
AppName=Asteria
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}
DefaultDirName={localappdata}\Programs\Asteria
DefaultGroupName=Asteria
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
WizardStyle=modern
DisableProgramGroupPage=yes
DisableDirPage=no
UsePreviousAppDir=yes
UsePreviousTasks=yes
UninstallDisplayIcon={app}\Asteria.exe
SetupIconFile={#ProjectRoot}\resources\icons\app.ico
OutputDir={#OutputDir}
OutputBaseFilename=Asteria-{#AppVersion}-windows-x64-setup
Compression=lzma2
SolidCompression=yes
AppMutex=Local\Asteria.Application
SetupMutex=Local\Asteria.Setup
CloseApplications=yes
RestartApplications=no
UninstallLogging=yes

[Languages]
Name: "chinesesimplified"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "创建桌面快捷方式"; Flags: unchecked

[Files]
Source: "{#PayloadDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Asteria"; Filename: "{app}\Asteria.exe"
Name: "{autodesktop}\Asteria"; Filename: "{app}\Asteria.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Asteria.exe"; Description: "启动 Asteria"; Flags: nowait postinstall skipifsilent unchecked

[Code]
var
  DeleteUserData: Boolean;

function GetFileAttributes(const FileName: String): LongWord;
  external 'GetFileAttributesW@kernel32.dll stdcall';

function UserDataRoot: String;
begin
  // Only this app's owned directory. Never the parent or an external media root.
  Result := ExpandConstant('{localappdata}\Asteria\Asteria');
end;

function IsInside(const Path, Root: String): Boolean;
begin
  Result := CompareText(Copy(AddBackslash(Path), 1, Length(AddBackslash(Root))),
                        AddBackslash(Root)) = 0;
end;

function HasReparsePoint(const Path: String): Boolean;
var
  Attributes: LongWord;
begin
  Attributes := GetFileAttributes(Path);
  Result := (Attributes <> $FFFFFFFF) and
            ((Attributes and FILE_ATTRIBUTE_REPARSE_POINT) <> 0);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  AppPath, DataPath: String;
begin
  Result := True;
  if CurPageID = wpSelectDir then begin
    AppPath := RemoveBackslashUnlessRoot(ExpandFileName(WizardDirValue));
    DataPath := UserDataRoot;
    if IsInside(AppPath, DataPath) or IsInside(DataPath, AppPath) then begin
      SuppressibleMsgBox('安装目录必须与收藏库和设置目录分开。', mbError, MB_OK, IDOK);
      Result := False;
    end;
  end;
end;

function InitializeUninstall: Boolean;
var
  Choice: Integer;
  Policy: String;
begin
  Result := True;
  DeleteUserData := False;
  Policy := ExpandConstant('{param:USERDATA|keep}');
  if (CompareText(Policy, 'keep') <> 0) and (CompareText(Policy, 'delete') <> 0) then begin
    Log('Invalid USERDATA option. Expected keep or delete.');
    Result := False;
    Exit;
  end;
  if UninstallSilent then begin
    DeleteUserData := CompareText(Policy, 'delete') = 0;
    Exit;
  end;
  Choice := TaskDialogMsgBox('卸载 Asteria',
    '是否保留用户数据？'#13#10#13#10 +
    '数据目录：' + UserDataRoot + #13#10 +
    '包含默认收藏库、默认目录内的原文件和缩略图，以及外观设置。'#13#10 +
    '自定义存储位置、其他收藏库和导入源文件始终保留。',
    mbConfirmation, MB_YESNOCANCEL, ['保留数据并卸载', '删除数据并卸载', '取消'], 0);
  if Choice = IDYES then Exit;
  if Choice <> IDNO then begin
    Result := False;
    Exit;
  end;
  DeleteUserData := MsgBox('永久删除默认收藏库和设置？'#13#10 +
    '此操作无法撤销。'#13#10 + UserDataRoot,
    mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
  Result := DeleteUserData;
end;

function ValidateDataTree(const Path, Root: String; Depth: Integer): Boolean;
var
  Entry: TFindRec;
begin
  Result := False;
  if (Depth > 256) or not IsInside(Path, Root) or HasReparsePoint(Path) then Exit;
  Result := True;
  if FindFirst(AddBackslash(Path) + '*', Entry) then begin
    try
      repeat
        if (Entry.Name <> '.') and (Entry.Name <> '..') then begin
          if ((Entry.Attributes and FILE_ATTRIBUTE_REPARSE_POINT) <> 0) then
            Result := False
          else if ((Entry.Attributes and FILE_ATTRIBUTE_DIRECTORY) <> 0) then
            Result := ValidateDataTree(AddBackslash(Path) + Entry.Name, Root, Depth + 1);
          if not Result then Exit;
        end;
      until not FindNext(Entry);
    finally
      FindClose(Entry);
    end;
  end;
end;

function RemoveDataTree(const Path, Root: String): Boolean;
var
  Entry: TFindRec;
  Child: String;
begin
  Result := False;
  if not IsInside(Path, Root) or HasReparsePoint(Path) then Exit;
  Result := True;
  if FindFirst(AddBackslash(Path) + '*', Entry) then begin
    try
      repeat
        if (Entry.Name <> '.') and (Entry.Name <> '..') then begin
          Child := AddBackslash(Path) + Entry.Name;
          if HasReparsePoint(Child) then
            Result := False
          else if ((Entry.Attributes and FILE_ATTRIBUTE_DIRECTORY) <> 0) then begin
            if not RemoveDataTree(Child, Root) then Result := False;
          end else if not DeleteFile(Child) then
            Result := False;
        end;
      until not FindNext(Entry);
    finally
      FindClose(Entry);
    end;
  end;
  if not RemoveDir(Path) then Result := False;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Root: String;
  Removed: Boolean;
begin
  if (CurUninstallStep <> usPostUninstall) or not DeleteUserData then Exit;
  Root := UserDataRoot;
  if not DirExists(Root) then Exit;
  Removed := False;
  if not CheckForMutexes('Local\Asteria.Application') and
     not HasReparsePoint(ExtractFileDir(Root)) and ValidateDataTree(Root, Root, 0) then
    Removed := RemoveDataTree(Root, Root);
  if Removed then
    Log('Removed default Asteria user data: ' + Root)
  else begin
    Log('Could not completely remove user data; remaining files preserved: ' + Root);
    SuppressibleMsgBox('程序已卸载，但部分用户数据已保留。请关闭 Asteria 并检查目录：'#13#10 + Root,
      mbError, MB_OK, IDOK);
  end;
end;
