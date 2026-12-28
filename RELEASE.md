## VoxKey 1.5.2 · macOS / Windows / Linux

## Русский

**Диктовка в нескольких полях на Mac и Windows.** В режиме «Во время речи» дождитесь первых слов, затем щёлкните в другом поле того же окна или нажмите Tab. Продолжайте говорить без перезапуска записи. Если VoxKey не может проверить поле или отделить новые слова, полный текст попадёт в буфер обмена. Проверьте уже введённые слова перед вставкой.

- **macOS 14+ · Apple Silicon** — распакуйте `VoxKey-1.5.2-arm64.zip` и перенесите приложение в «Программы». Сборка без Developer ID и нотариального заверения. После обновления может понадобиться заново добавить VoxKey в «Универсальный доступ».
- **Windows x64 · экспериментальная** — выберите `setup.exe` для установки без прав администратора или распакуйте Windows ZIP для портативного запуска. Установщик без подписи, возможны предупреждения SmartScreen. Установка и распознавание проверены через Wine. Ввод и микрофон на настоящей Windows ещё не проверены. Если при смене поля остались неподтверждённые слова, они сохраняются в полной копии текста в буфере.
- **Linux x86-64 · первая экспериментальная сборка** — DEB для Ubuntu 22.04+ или TAR.GZ с [зависимостями](https://github.com/viamindev/pepekey/blob/v1.5.2/BUILD.md#linux-x86-64). Запускайте диктовку кнопкой или через Ctrl + Alt + Space в X11. В Wayland можно назначить сочетание для `/opt/voxkey/voxkey --toggle` после установки DEB. Результат копируется в буфер, вставьте его вручную.

## English

**Dictate into multiple fields on Mac and Windows.** In As you speak mode, wait for the first words to appear, then click another field in the same window or press Tab. Keep speaking without restarting the recording. If VoxKey cannot verify the target or separate the new words, it copies the whole transcript. Check partial edits before pasting.

- **macOS 14+ · Apple Silicon** — unzip `VoxKey-1.5.2-arm64.zip` and move VoxKey to Applications. This build has no Developer ID signature or Apple notarization. You may need to remove and re-add VoxKey in Accessibility after updating.
- **Windows x64 · experimental** — run the per-user `setup.exe` or extract the portable Windows ZIP. SmartScreen may warn about the unsigned installer. Installation and recognition were tested under Wine. Microphone and typing still need testing on native Windows. Unconfirmed words at a field switch are preserved in a full clipboard copy.
- **Linux x86-64 · first experimental build** — install the DEB on Ubuntu 22.04+ or extract the TAR.GZ and install the [dependencies](https://github.com/viamindev/pepekey/blob/v1.5.2/BUILD.md#linux-x86-64). Use the record button or Ctrl + Alt + Space under X11. On Wayland, bind a desktop shortcut to `/opt/voxkey/voxkey --toggle` for the DEB installation. Paste the result manually from the clipboard.

## VoxKey 1.5.1 · Windows x64 / macOS 14+ Apple Silicon

**Windows** · Запустите **VoxKey-1.5.1-windows-x64-setup.exe** для установки без прав администратора. Ярлык появится в меню «Пуск». Для запуска без установки распакуйте **VoxKey-1.5.1-windows-x64.zip** целиком. Ctrl + Alt + Space начинает и останавливает диктовку.

Windows-версия экспериментальная. Установка и распознавание проверены через Wine. Микрофон и ввод в приложениях на настоящей Windows ещё не проверены. Установщик без подписи, возможны предупреждения SmartScreen.

**Mac** · Распакуйте **VoxKey-1.5.1-arm64.zip** и перенесите VoxKey в «Программы».

Исправили смену сочетания клавиш. Если macOS перехватывает нажатие, откройте «Изменить сочетание», выберите модификаторы и клавишу мышью, затем нажмите «Сохранить». При отмене или ошибке регистрации прежнее сочетание сохраняется.

Сборка без Developer ID и нотариального заверения. После обновления может понадобиться повторно добавить VoxKey в «Универсальный доступ».

## English

**Windows** · Run **VoxKey-1.5.1-windows-x64-setup.exe** to install for the current user without admin rights. Launch VoxKey from Start. For portable use, extract **VoxKey-1.5.1-windows-x64.zip** in full. Ctrl + Alt + Space starts and stops dictation.

The experimental Windows build was tested under Wine for installation and recognition. Physical microphone capture and typing still need testing on native Windows. The installer is unsigned and SmartScreen may warn on launch.

**Mac** · Unzip **VoxKey-1.5.1-arm64.zip** and move VoxKey to Applications.

Fixed shortcut editing on macOS. If the system intercepts your keystroke, open Change shortcut, select modifiers and a key with the mouse, then click Save. Canceling or choosing an unavailable combination keeps the previous shortcut.

This preview has no Developer ID signature or Apple notarization. You may need to remove and re-add VoxKey in Accessibility after updating.

## VoxKey 1.5.0 · macOS 14+ · Apple Silicon / Windows x64

Новая лента реагирует на голос и учитывает настройку уменьшения движения. Для Windows распакуйте весь архив **VoxKey-1.5.0-windows-x64.zip** и запустите VoxKey.exe. Ctrl + Alt + Space начинает и останавливает диктовку. Версия экспериментальная, проверена через Wine.

**Тестовая сборка для Mac.** У приложения нет подписи Developer ID и нотариального заверения Apple. Gatekeeper может заблокировать запуск.

- В меню видны язык диктовки, режим записи и способ ввода. В разделе «Ввод» можно выбрать «Во время речи», «После записи» или «Только копировать».
- Автовставка сверяет поле и положение курсора. Если проверка не прошла, текст остаётся в буфере обмена. При копировании на несколько секунд появляется значок буфера.
- При смене языка интерфейса сохраняется статус приложения. VoxKey проверяет сочетания клавиш на конфликты с macOS.

Распакуйте **VoxKey-1.5.0-arm64.zip** в «Программы». Разрешите микрофон. Для автоматического ввода понадобится «Универсальный доступ». После обновления может понадобиться заново добавить VoxKey в список разрешений. По умолчанию удерживайте ⌃⌥Пробел. Запись ограничена пятью минутами.

## English

The new listening ribbon follows your voice and respects reduced motion. On Windows, extract **VoxKey-1.5.0-windows-x64.zip** and run VoxKey.exe. Ctrl + Alt + Space starts and stops dictation. This experimental Windows build was tested under Wine.

**Mac preview.** No Developer ID signature or Apple notarization. Gatekeeper may block launch.

- Check the dictation language, recording mode and output in the menu. Under Output, choose As you speak, Paste after recording or Clipboard only.
- VoxKey checks the original field and cursor before pasting. If verification fails, the text stays on the clipboard. A clipboard icon briefly confirms copying.
- Switching interface languages preserves the current status. VoxKey checks for conflicts with macOS shortcuts.

Unzip **VoxKey-1.5.0-arm64.zip** into Applications. Allow microphone access. Automatic typing also requires Accessibility permission. You may need to remove and re-add VoxKey after updating. Hold ⌃⌥Space by default. Recordings stop after five minutes.
