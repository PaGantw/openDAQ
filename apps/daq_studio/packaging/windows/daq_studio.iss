; Inno Setup script for openDAQ Studio. Built by package.ps1 with /DAppVersion=... /DSourceDir=... /DOutputDir=...
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #error SourceDir is not set
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif

[Setup]
AppId={{6D7B0E3A-5E51-4B64-9C0B-DA95D0D1F5A1}
AppName=openDAQ Studio
AppVersion={#AppVersion}
AppPublisher=openDAQ Studio
DefaultDirName={autopf}\openDAQ Studio
DefaultGroupName=openDAQ Studio
UninstallDisplayIcon={app}\opendaq_studio.exe
OutputDir={#OutputDir}
OutputBaseFilename=openDAQ-Studio-{#AppVersion}-setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; For the current user, without administrator rights; the first page offers "for all users"
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
WizardStyle=modern
ShowLanguageDialog=auto
; Qt 6 needs Windows 10 version 1809
MinVersion=10.0.17763

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
; Inno Setup has no Traditional Chinese file: the pages that a customer sees are translated below, the rest is English
Name: "zhtw"; MessagesFile: "compiler:Default.isl"

[LangOptions]
zhtw.LanguageName=繁體中文
zhtw.LanguageID=$0404
zhtw.DialogFontName=Microsoft JhengHei UI

[Messages]
zhtw.SetupAppTitle=安裝程式
zhtw.SetupWindowTitle=安裝 %1
zhtw.UninstallAppTitle=解除安裝
zhtw.UninstallAppFullTitle=解除安裝 %1
zhtw.ConfirmTitle=確認
zhtw.ErrorTitle=錯誤
zhtw.ExitSetupTitle=結束安裝
zhtw.ExitSetupMessage=安裝尚未完成。現在結束的話，程式不會被安裝。%n%n要結束安裝嗎？
zhtw.WinVersionTooLowError=這個程式需要 %1 %2 或更新的版本。
zhtw.PrivilegesRequiredOverrideTitle=選擇安裝方式
zhtw.PrivilegesRequiredOverrideInstruction=要為誰安裝？
zhtw.PrivilegesRequiredOverrideText1=%1 可以安裝給所有使用者（需要系統管理員權限），或只安裝給您自己。
zhtw.PrivilegesRequiredOverrideText2=%1 可以只安裝給您自己，或安裝給所有使用者（需要系統管理員權限）。
zhtw.PrivilegesRequiredOverrideAllUsers=安裝給所有使用者(&A)
zhtw.PrivilegesRequiredOverrideAllUsersRecommended=安裝給所有使用者(&A)（建議）
zhtw.PrivilegesRequiredOverrideCurrentUser=只安裝給我(&M)
zhtw.PrivilegesRequiredOverrideCurrentUserRecommended=只安裝給我(&M)（建議）
zhtw.ButtonBack=< 上一步(&B)
zhtw.ButtonNext=下一步(&N) >
zhtw.ButtonInstall=安裝(&I)
zhtw.ButtonOK=確定
zhtw.ButtonCancel=取消
zhtw.ButtonYes=是(&Y)
zhtw.ButtonNo=否(&N)
zhtw.ButtonFinish=完成(&F)
zhtw.ButtonBrowse=瀏覽(&B)...
zhtw.ButtonWizardBrowse=瀏覽(&R)...
zhtw.ButtonNewFolder=建立新資料夾(&M)
zhtw.ClickNext=按「下一步」繼續，或按「取消」結束安裝。
zhtw.BrowseDialogTitle=瀏覽資料夾
zhtw.BrowseDialogLabel=請選擇資料夾，然後按「確定」。
zhtw.WizardSelectDir=選擇安裝位置
zhtw.SelectDirDesc=[name] 要安裝在哪裡？
zhtw.SelectDirLabel3=[name] 會安裝到下面的資料夾。
zhtw.SelectDirBrowseLabel=按「下一步」繼續。要換資料夾的話，請按「瀏覽」。
zhtw.DiskSpaceGBLabel=至少需要 [gb] GB 的可用空間。
zhtw.DiskSpaceMBLabel=至少需要 [mb] MB 的可用空間。
zhtw.DirExistsTitle=資料夾已存在
zhtw.DirExists=資料夾：%n%n%1%n%n已經存在。仍然要安裝到這裡嗎？
zhtw.WizardSelectTasks=選擇附加工作
zhtw.SelectTasksDesc=還要執行哪些工作？
zhtw.SelectTasksLabel2=請選擇安裝 [name] 時要一起執行的工作，然後按「下一步」。
zhtw.WizardSelectProgramGroup=選擇開始功能表資料夾
zhtw.SelectStartMenuFolderDesc=捷徑要放在哪裡？
zhtw.SelectStartMenuFolderLabel3=捷徑會建立在下面的開始功能表資料夾。
zhtw.SelectStartMenuFolderBrowseLabel=按「下一步」繼續。要換資料夾的話，請按「瀏覽」。
zhtw.WizardReady=準備安裝
zhtw.ReadyLabel1=已經準備好安裝 [name]。
zhtw.ReadyLabel2a=按「安裝」開始，或按「上一步」修改設定。
zhtw.ReadyLabel2b=按「安裝」開始。
zhtw.ReadyMemoDir=安裝位置：
zhtw.ReadyMemoGroup=開始功能表資料夾：
zhtw.ReadyMemoTasks=附加工作：
zhtw.WizardPreparing=正在準備安裝
zhtw.PreparingDesc=正在準備安裝 [name]。
zhtw.ApplicationsFound=下列程式正在使用要更新的檔案，建議讓安裝程式自動關閉它們。
zhtw.ApplicationsFound2=下列程式正在使用要更新的檔案，建議讓安裝程式自動關閉它們。安裝完成後會嘗試重新啟動。
zhtw.CloseApplications=自動關閉程式(&A)
zhtw.DontCloseApplications=不要關閉程式(&D)
zhtw.WizardInstalling=正在安裝
zhtw.InstallingLabel=正在安裝 [name]，請稍候。
zhtw.StatusCreateDirs=正在建立資料夾...
zhtw.StatusExtractFiles=正在解壓縮檔案...
zhtw.StatusCreateIcons=正在建立捷徑...
zhtw.StatusRunProgram=正在完成安裝...
zhtw.FinishedHeadingLabel=[name] 安裝完成
zhtw.FinishedLabelNoIcons=[name] 已經安裝到這台電腦。
zhtw.FinishedLabel=[name] 已經安裝到這台電腦，可以用捷徑啟動。
zhtw.ClickFinish=按「完成」結束安裝。
zhtw.ConfirmUninstall=確定要移除 %1 和它的所有元件嗎？
zhtw.UninstallStatusLabel=正在移除 %1，請稍候。
zhtw.UninstalledAll=已經移除 %1。
zhtw.WizardUninstalling=解除安裝狀態
zhtw.StatusUninstalling=正在移除 %1...

[CustomMessages]
english.DesktopIcon=Create a desktop shortcut
english.Shortcuts=Shortcuts:
english.StartProgram=Start openDAQ Studio
zhtw.DesktopIcon=建立桌面捷徑
zhtw.Shortcuts=捷徑：
zhtw.StartProgram=啟動 openDAQ Studio

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopIcon}"; GroupDescription: "{cm:Shortcuts}"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\openDAQ Studio"; Filename: "{app}\opendaq_studio.exe"
Name: "{group}\openDAQ Studio 使用手冊"; Filename: "{app}\manual\openDAQ_Studio_Manual_zh-TW.html"; Check: FileExists(ExpandConstant('{app}\manual\openDAQ_Studio_Manual_zh-TW.html'))
Name: "{group}\openDAQ Studio User Manual"; Filename: "{app}\manual\openDAQ_Studio_Manual_en.html"; Check: FileExists(ExpandConstant('{app}\manual\openDAQ_Studio_Manual_en.html'))
Name: "{autodesktop}\openDAQ Studio"; Filename: "{app}\opendaq_studio.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\opendaq_studio.exe"; Description: "{cm:StartProgram}"; Flags: nowait postinstall skipifsilent
