Unicode true
RequestExecutionLevel user
AllowSkipFiles off
!include "MUI2.nsh"
!include "x64.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
Var Update
Var Portable
!define APPKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\PepeKey"
Name "PepeKey ${VERSION}"
OutFile "${SETUP}"
InstallDir "$LOCALAPPDATA\Programs\PepeKey"
SetCompressor /SOLID lzma
SetCompressorDictSize 8
ShowInstDetails nevershow
ShowUninstDetails nevershow
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "PepeKey"
VIAddVersionKey "FileDescription" "PepeKey Setup (Windows x64)"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "PepeKey contributors"
!define MUI_ICON "PepeKey.ico"
!define MUI_UNICON "PepeKey.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "$(Welcome)"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\PepeKey.exe"
!define MUI_FINISHPAGE_RUN_TEXT "$(Launch)"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Russian"
LangString Welcome ${LANG_ENGLISH} "Offline dictation in English and Russian.$\r$\n$\r$\nSetup installs PepeKey and its models for your account and adds a Start menu shortcut. No administrator access is required.$\r$\n$\r$\nPress Ctrl + Alt + Space to start and stop dictation. Settings are available from the system tray."
LangString Welcome ${LANG_RUSSIAN} "Локальная диктовка на русском и английском.$\r$\n$\r$\nУстановщик добавит PepeKey и модели в ваш профиль и создаст ярлык в меню «Пуск». Права администратора не нужны.$\r$\n$\r$\nCtrl + Alt + Space начинает и останавливает диктовку. Настройки доступны в трее."
LangString Launch ${LANG_ENGLISH} "Launch PepeKey"
LangString Launch ${LANG_RUSSIAN} "Запустить PepeKey"
LangString Busy ${LANG_ENGLISH} "Quit PepeKey from the system tray first."
LangString Busy ${LANG_RUSSIAN} "Сначала закройте PepeKey через меню в трее."

!macro CheckRunning
 FindWindow $0 "PepeKeyTray" "PepeKey"
 ${If} $0 != 0
  MessageBox MB_OK|MB_ICONEXCLAMATION "$(Busy)" /SD IDOK
  SetErrorLevel 2
  Abort
 ${EndIf}
!macroend

Function .onInit
 ${IfNot} ${RunningX64}
  MessageBox MB_OK|MB_ICONSTOP "PepeKey requires 64-bit Windows." /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 ${GetParameters} $R0
 ClearErrors
 ${GetOptions} $R0 "/UPDATE" $R1
 ${IfNot} ${Errors}
  StrCpy $Update 1
  IfFileExists "$INSTDIR\PepeKey.exe" +2 0
  Abort
  SetRegView 64
  ReadRegStr $0 HKCU "${APPKEY}" "InstallLocation"
  ${If} $0 != $INSTDIR
   StrCpy $Portable 1
  ${EndIf}
  StrCpy $1 100
  ${Do}
   FindWindow $0 "PepeKeyTray" "PepeKey"
   ${If} $0 == 0
    ${ExitDo}
   ${EndIf}
   Sleep 100
   IntOp $1 $1 - 1
  ${LoopUntil} $1 == 0
  Sleep 300
 ${EndIf}
 !insertmacro CheckRunning
FunctionEnd

Function .onInstFailed
 SetErrorLevel 2
 ${If} $Update == 1
  MessageBox MB_OK|MB_ICONEXCLAMATION "$(Busy)" /SD IDOK
  IfFileExists "$INSTDIR\PepeKey.exe" 0 +2
  Exec '"$INSTDIR\PepeKey.exe"'
 ${EndIf}
FunctionEnd

Function un.onInit
 !insertmacro CheckRunning
FunctionEnd

Section "PepeKey"
 SetShellVarContext current
 SetRegView 64
 SetOutPath "$INSTDIR"
 File "${PAYLOAD}/PepeKey.exe"
 File "${PAYLOAD}/LICENSE"
 File "${PAYLOAD}/LICENSE-nnnoiseless"
 File "${PAYLOAD}/NOTICE.md"
 File "${PAYLOAD}/README.md"
 File "${PAYLOAD}/THIRD-PARTY.txt"
 SetOutPath "$INSTDIR\models"
 File "${PAYLOAD}/models/*.gz"
 SetOutPath "$INSTDIR"
 ${If} $Portable != 1
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 CreateShortcut "$SMPROGRAMS\PepeKey.lnk" "$INSTDIR\PepeKey.exe"
 WriteRegStr HKCU "${APPKEY}" "DisplayName" "PepeKey"
 WriteRegStr HKCU "${APPKEY}" "DisplayVersion" "${VERSION}"
 WriteRegStr HKCU "${APPKEY}" "DisplayIcon" "$INSTDIR\PepeKey.exe"
 WriteRegStr HKCU "${APPKEY}" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "${APPKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
 WriteRegStr HKCU "${APPKEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
 WriteRegDWORD HKCU "${APPKEY}" "NoRepair" 1
 WriteRegDWORD HKCU "${APPKEY}" "NoModify" 1
 WriteRegDWORD HKCU "${APPKEY}" "EstimatedSize" ${SIZE_KB}
 ${EndIf}
 ${If} $Update == 1
  Exec '"$INSTDIR\PepeKey.exe"'
 ${EndIf}
SectionEnd

Section "Uninstall"
 SetShellVarContext current
 SetRegView 64
 ReadRegStr $0 HKCU "${APPKEY}" "InstallLocation"
 ${If} $0 != $INSTDIR
  SetErrorLevel 3
  Abort
 ${EndIf}
 Delete "$SMPROGRAMS\PepeKey.lnk"
 Delete "$INSTDIR\PepeKey.exe"
 Delete "$INSTDIR\LICENSE"
 Delete "$INSTDIR\LICENSE-nnnoiseless"
 Delete "$INSTDIR\NOTICE.md"
 Delete "$INSTDIR\README.md"
 Delete "$INSTDIR\THIRD-PARTY.txt"
 Delete "$INSTDIR\models\en-ru-uk.tzf.gz"
 Delete "$INSTDIR\models\silero_vad.onnx.gz"
 Delete "$INSTDIR\models\tinypar.tpar.gz"
 RMDir "$INSTDIR\models"
 Delete "$INSTDIR\Uninstall.exe"
 DeleteRegKey HKCU "${APPKEY}"
 RMDir "$INSTDIR"
SectionEnd
