## VoxKey 1.5.1 · macOS 14+ · Apple Silicon

Исправили смену сочетания клавиш. Если macOS перехватывает нажатие, откройте «Изменить сочетание», выберите модификаторы и клавишу мышью, затем нажмите «Сохранить». При отмене или ошибке регистрации прежнее сочетание сохраняется.

Сборка без Developer ID и нотариального заверения. После обновления может понадобиться повторно добавить VoxKey в «Универсальный доступ».

[Windows x64 · 1.5.0](https://github.com/viamindev/voxkey/releases/tag/v1.5.0)

## English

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
