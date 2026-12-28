Unicode true
RequestExecutionLevel user
!include "MUI2.nsh"
!include "x64.nsh"
!include "LogicLib.nsh"
!define APPKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\VoxKey"
Name "VoxKey ${VERSION}"
OutFile "${SETUP}"
InstallDir "$LOCALAPPDATA\Programs\VoxKey"
SetCompressor /SOLID lzma
SetCompressorDictSize 8
ShowInstDetails nevershow
ShowUninstDetails nevershow
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "VoxKey"
VIAddVersionKey "FileDescription" "VoxKey Setup (Windows x64)"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "VoxKey contributors"
!define MUI_ICON "VoxKey.ico"
!define MUI_UNICON "VoxKey.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "$(Welcome)"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\VoxKey.exe"
!define MUI_FINISHPAGE_RUN_TEXT "$(Launch)"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Russian"
LangString Welcome ${LANG_ENGLISH} "Offline dictation in English and Russian.$\r$\n$\r$\nSetup installs VoxKey and its models for your account and adds a Start menu shortcut. No administrator access is required.$\r$\n$\r$\nPress Ctrl + Alt + Space to start and stop dictation. Settings are available from the system tray."
LangString Welcome ${LANG_RUSSIAN} "Локальная диктовка на русском и английском.$\r$\n$\r$\nУстановщик добавит VoxKey и модели в ваш профиль и создаст ярлык в меню «Пуск». Права администратора не нужны.$\r$\n$\r$\nCtrl + Alt + Space начинает и останавливает диктовку. Настройки доступны в трее."
LangString Launch ${LANG_ENGLISH} "Launch VoxKey"
LangString Launch ${LANG_RUSSIAN} "Запустить VoxKey"
LangString Busy ${LANG_ENGLISH} "Quit VoxKey from the system tray first."
LangString Busy ${LANG_RUSSIAN} "Сначала закройте VoxKey через меню в трее."

!macro CheckRunning
 FindWindow $0 "VoxKeyTray" "VoxKey"
 ${If} $0 != 0
  MessageBox MB_OK|MB_ICONEXCLAMATION "$(Busy)" /SD IDOK
  SetErrorLevel 2
  Abort
 ${EndIf}
!macroend

Function .onInit
 ${IfNot} ${RunningX64}
  MessageBox MB_OK|MB_ICONSTOP "VoxKey requires 64-bit Windows." /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 !insertmacro CheckRunning
FunctionEnd

Function un.onInit
 !insertmacro CheckRunning
FunctionEnd

Section "VoxKey"
 SetShellVarContext current
 SetRegView 64
 SetOutPath "$INSTDIR"
 File "${PAYLOAD}/VoxKey.exe"
 File "${PAYLOAD}/LICENSE"
 File "${PAYLOAD}/LICENSE-nnnoiseless"
 File "${PAYLOAD}/NOTICE.md"
 File "${PAYLOAD}/README.md"
 File "${PAYLOAD}/THIRD-PARTY.txt"
 SetOutPath "$INSTDIR\models"
 File "${PAYLOAD}/models/*.gz"
 SetOutPath "$INSTDIR"
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 CreateShortcut "$SMPROGRAMS\VoxKey.lnk" "$INSTDIR\VoxKey.exe"
 WriteRegStr HKCU "${APPKEY}" "DisplayName" "VoxKey"
 WriteRegStr HKCU "${APPKEY}" "DisplayVersion" "${VERSION}"
 WriteRegStr HKCU "${APPKEY}" "DisplayIcon" "$INSTDIR\VoxKey.exe"
 WriteRegStr HKCU "${APPKEY}" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "${APPKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
 WriteRegStr HKCU "${APPKEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
 WriteRegDWORD HKCU "${APPKEY}" "NoRepair" 1
 WriteRegDWORD HKCU "${APPKEY}" "NoModify" 1
 WriteRegDWORD HKCU "${APPKEY}" "EstimatedSize" ${SIZE_KB}
SectionEnd

Section "Uninstall"
 SetShellVarContext current
 SetRegView 64
 ReadRegStr $0 HKCU "${APPKEY}" "InstallLocation"
 ${If} $0 != $INSTDIR
  SetErrorLevel 3
  Abort
 ${EndIf}
 Delete "$SMPROGRAMS\VoxKey.lnk"
 Delete "$INSTDIR\VoxKey.exe"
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
